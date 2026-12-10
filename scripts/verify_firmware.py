"""Verify flash images, partition bounds and embedded assets without a board."""
import argparse
import gzip
import hashlib
import json
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LAYOUT = struct.Struct("<HBBII16sI")
FLASH = {"base": 4 << 20, **{profile: 16 << 20 for profile in ("n16r8", "n16r8-perf-min", "n16r8-perf-none")}}
ASSETS = ["index.html", "css/dashboard.css", "js/dashboard.js"]


def check(condition, detail):
    if not condition:
        raise ValueError(detail)


def image(path, capacity, chip_id=9):
    data = path.read_bytes()
    check(len(data) >= 24 and data[0] == 0xE9, f"{path.name}: invalid ESP image")
    check(struct.unpack_from("<H", data, 12)[0] == chip_id, f"{path.name}: unexpected chip ID")
    check((1 << (20 + (data[3] >> 4))) == capacity, f"{path.name}: wrong flash capacity")
    cursor, checksum = 24, 0xEF
    segments = []
    for _ in range(data[1]):
        _, length = struct.unpack_from("<II", data, cursor)
        start = cursor + 8
        cursor = start + length
        check(cursor <= len(data), f"{path.name}: image segment truncated")
        segment = data[start:cursor]
        for byte in segment:
            checksum ^= byte
        segments.append(segment)
    checksum_offset = cursor | 15
    check(checksum_offset < len(data) and data[checksum_offset] == checksum, f"{path.name}: bad image checksum")
    if data[23]:
        end = checksum_offset + 1
        check(hashlib.sha256(data[:end]).digest() == data[end:end + 32], f"{path.name}: bad image digest")
    return data, segments


def partitions(path, capacity, app_label="factory"):
    data = path.read_bytes()
    check(len(data) <= 0x1000 and len(data) % LAYOUT.size == 0, "invalid partition table length")
    rows, end, has_md5 = {}, 0x9000, False
    for pos in range(0, len(data), LAYOUT.size):
        entry = data[pos:pos + LAYOUT.size]
        magic, kind, subtype, offset, size, raw_name, _ = LAYOUT.unpack(entry)
        if magic == 0xEBEB:
            check(entry[16:] == hashlib.md5(data[:pos], usedforsecurity=False).digest(), "bad partition MD5")
            has_md5 = True
            break
        check(magic == 0x50AA, "invalid partition magic")
        name = raw_name.split(b"\0", 1)[0].decode("ascii")
        align = 0x10000 if kind == 0 else 0x1000
        check(name not in rows and offset % align == 0 and size and offset >= end
              and offset + size <= capacity, f"{name}: invalid partition bounds")
        end = offset + size
        rows[name] = {"type": kind, "subtype": subtype, "offset": offset, "bytes": size}
    check(has_md5, "partition table lacks MD5")
    check(rows.get(app_label, {}).get("offset") == 0x10000 and rows[app_label]["type"] == 0, "app address mismatch")
    return rows


def verify(build, profile, version):
    capacity = FLASH[profile]
    loader, _ = image(build / "bootloader.bin", capacity)
    firmware, segments = image(build / "firmware.bin", capacity)
    table = partitions(build / "partitions.bin", capacity)
    check(len(loader) <= 0x8000 and len(firmware) <= table["factory"]["bytes"], "firmware does not fit")
    check(struct.unpack_from("<I", segments[0])[0] == 0xABCD5432, "missing app descriptor")
    observed_version = segments[0][16:48].split(b"\0", 1)[0].decode("ascii")
    check(observed_version == version, f"app version {observed_version} differs from {version}")
    config = (ROOT / f"sdkconfig.totet-s3-{profile}").read_text(encoding="utf-8")
    if int(version.split(".")[1]) >= 2:
        expected_dns = {"type": 1, "subtype": 2, "offset": 0x310000, "bytes": 0x40000}
        check(table.get("dns_rules") == expected_dns, "DNS persistence partition differs")
        for setting in ("CONFIG_ESP_NETIF_SET_DNS_PER_DEFAULT_NETIF=y", "CONFIG_LWIP_MAX_SOCKETS=24"):
            check(setting in config.splitlines(), f"DNS runtime configuration missing {setting}")
    if profile.startswith("n16r8"):
        for setting in ("CONFIG_SPIRAM=y", "CONFIG_SPIRAM_MODE_OCT=y", "CONFIG_SPIRAM_IGNORE_NOTFOUND=y"):
            check(setting in config.splitlines(), f"n16r8 missing {setting}")
    else:
        check("CONFIG_SPIRAM=y" not in config.splitlines(), "base unexpectedly requires PSRAM")
    generated = (build / "totet_web_assets.c").read_text(encoding="ascii")
    asset_sizes = {}
    for i, name in enumerate(ASSETS):
        block = re.search(r"asset_%d\[\] = \{([^}]+)\}" % i, generated)
        check(block is not None, f"missing generated asset {name}")
        blob = bytes(int(hex_value, 16) for hex_value in re.findall(r"0x([0-9A-Fa-f]{2})\b", block[1]))
        check(gzip.decompress(blob) == (ROOT / "web" / name).read_bytes(), f"stale asset {name}")
        check(any(blob in segment for segment in segments), f"asset not linked in any segment: {name}")
        asset_sizes[name] = len(blob)
    return {"version": version, "profile": profile, "flash_bytes": capacity,
            "bootloader_bytes": len(loader), "firmware_bytes": len(firmware),
            "partition_table": table, "gzip_assets_bytes": asset_sizes}


if __name__ == "__main__":
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("profile", choices=FLASH)
    args.add_argument("--output", type=Path)
    opts = args.parse_args()
    path = ROOT / ".pio" / "build" / ("totet-s3-" + opts.profile)
    version = (ROOT / "VERSION").read_text().strip()
    if opts.profile.startswith("n16r8-perf-"):
        version += opts.profile.removeprefix("n16r8")
    result = json.dumps(verify(path, opts.profile, version), indent=2) + "\n"
    if opts.output:
        opts.output.parent.mkdir(parents=True, exist_ok=True)
        opts.output.write_text(result, encoding="utf-8")
    print(result, end="")

