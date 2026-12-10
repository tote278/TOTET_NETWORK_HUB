"""Verify and package a SLAVE app-only release without opening a serial port."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
from zipfile import ZIP_DEFLATED, ZipFile

from verify_firmware import ROOT, check, image, partitions


def pack(profile, reference, revision):
    flash_bytes = 4 << 20
    suffix = "-ble" if profile == "ble" else ""
    build = ROOT / "slave" / ".pio" / "build" / f"totet-display-esp32{suffix}"
    app, segments = image(build / "firmware.bin", flash_bytes, chip_id=0)
    table_path = build / "partitions.bin"
    table = partitions(table_path, flash_bytes, app_label="app0")
    check(len(app) <= table["app0"]["bytes"], "app exceeds the existing slot")
    banner = rb"TOTET Smart Display ([0-9][0-9a-zA-Z.-]{0,30}) ready\x00"
    versions = {match.decode("ascii") for segment in segments for match in re.findall(banner, segment)}
    check(len(versions) == 1, "expected one SLAVE version banner in the app")
    version = versions.pop()
    partition_bytes = table_path.read_bytes()
    if reference:
        check(reference.stat().st_size == flash_bytes, "expected the 4 MiB SLAVE backup")
        with reference.open("rb") as stream:
            stream.seek(0x8000)
            check(stream.read(len(partition_bytes)) == partition_bytes, "SLAVE app layout differs from backup")

    digest = sha256(app).hexdigest()
    manifest = {"version": version, "profile": profile, "target": "esp32", "app_only": True,
                "flash_bytes": flash_bytes, "flash_offsets": {"firmware.bin": "0x10000"},
                "slot_bytes": table["app0"]["bytes"], "partition_sha256": sha256(partition_bytes).hexdigest(),
                "partition_matches_backup": bool(reference), "files": {"firmware.bin": {"sha256": digest, "bytes": len(app)}}}
    release = ROOT / "artifacts" / "release"
    release.mkdir(parents=True, exist_ok=True)
    variant = f"{profile}-{revision}" if revision else profile
    if revision:
        manifest["revision"] = revision
    path = release / f"totet-smart-display-{version}-esp32-{variant}-app-only.zip"
    sums = f"{digest}  firmware.bin\n"
    if path.exists():
        with ZipFile(path) as archive:
            check(archive.testzip() is None and archive.read("firmware.bin") == app and
                  json.loads(archive.read("manifest.json")) == manifest and
                  archive.read("SHA256SUMS.txt").decode("ascii") == sums,
                  f"{path.name} already exists with different contents")
    else:
        with ZipFile(path, "x", ZIP_DEFLATED) as archive:
            archive.writestr("firmware.bin", app)
            archive.writestr("manifest.json", json.dumps(manifest, indent=2) + "\n")
            archive.writestr("SHA256SUMS.txt", sums)
    archive_digest = sha256(path.read_bytes()).hexdigest()
    path.with_suffix(".zip.sha256").write_text(f"{archive_digest}  {path.name}\n", encoding="ascii")
    print(json.dumps({"file": path.name, "zip_sha256": archive_digest, **manifest}, indent=2))


if __name__ == "__main__":
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("profile", choices=("ap", "ble"))
    args.add_argument("--partition-reference", type=Path)
    args.add_argument("--revision", choices=("ram",))
    options = args.parse_args()
    pack(options.profile, options.partition_reference, options.revision)
