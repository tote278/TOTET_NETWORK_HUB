"""Package the verified MASTER application only. Offline, no serial or network access."""
from pathlib import Path
import json
from hashlib import sha256
from zipfile import ZipFile,ZIP_DEFLATED
from verify_firmware import ROOT,check,verify

def digest(data):
    return sha256(data).hexdigest()

def package():
    profile="n16r8-perf-none"
    version=(ROOT/"VERSION").read_text().strip()
    build=ROOT/".pio"/"build"/("totet-s3-"+profile)
    release=ROOT/"artifacts/release"
    old=release/"totet-0.4.0-alpha.2-time.1-n16r8-perf-none.zip"
    check(digest(old.read_bytes())=="b3e53ba0cb7a2e22f1dd8364038b4abfcfc9387efb60a7d8b39dd66bc117333f","rollback ZIP changed")
    with ZipFile(old) as z:
        partition=z.read("partitions.bin")
        rollback=digest(z.read("firmware.bin"))
    check(rollback=="23c7e945f44a4c4f42b790be88b55c78090b2d093664e070eec2714030cdd7d2","rollback app")
    if version in ("0.5.0-alpha.1-diag1", "0.5.0-alpha.1-diag2"):
        old = release / "totet-0.5.0-alpha.1-qr1-n16r8-perf-none-app-only.zip"
        check(digest(old.read_bytes()) == "3952494a6ab67db32b31af24b388c2a572949cbdf6c6874fb938071cde8b27af", "qr1 rollback ZIP")
        with ZipFile(old) as prior:
            rollback = digest(prior.read("firmware.bin"))
        check(rollback == "ec0102d18805d9d86a5e53744f1bd5291ceafeaf6f9ac8b2be4bafaa33711d67", "qr1 rollback app")
    if version == "0.5.0-alpha.1-bridge1":
        previous = release / "totet-0.5.0-alpha.1-diag2-n16r8-perf-none-app-only.zip"
        check(digest(previous.read_bytes()) == "90c852e1c0525cd12fcf3e4e01619a435a5a7a22b8965dca89e597f6fe4aa68e", "diag2 rollback ZIP")
        with ZipFile(previous) as prior:
            rollback = digest(prior.read("firmware.bin"))
        check(rollback == "203edf581c254640e607cfeacb9f3ff8fc6f8798c0cdb3f98d06eb0281afb4ed", "diag2 rollback app")
    if version == "0.5.0-alpha.1-bridge2":
        previous = release / "totet-0.5.0-alpha.1-bridge1-n16r8-perf-none-app-only.zip"
        check(digest(previous.read_bytes()) == "e8774e55e526a5ecd95fdbf5100eef31fe9d3b82f8dffd044dd5afea0e65cf45", "bridge1 rollback ZIP")
        with ZipFile(previous) as prior:
            rollback = digest(prior.read("firmware.bin"))
        check(rollback == "658e41bdc44920a4a091b7548b68ac7f298e013bd08a4193c0d17ca0612a1568", "bridge1 rollback app")
    if version == "0.5.0-alpha.1-bridge3":
        previous = release / "totet-0.5.0-alpha.1-bridge2-n16r8-perf-none-app-only.zip"
        check(digest(previous.read_bytes()) == "e00442d39ad0b72a06f170cbbaa9cdbbe10ac1a89cac9da023d5ccec934d4285", "bridge2 rollback ZIP")
        with ZipFile(previous) as prior:
            rollback = digest(prior.read("firmware.bin"))
        check(rollback == "4ee9fa8140d0c0aa1ad5376b50132596846f87b7f657a0a088f19aa7197256f3", "bridge2 rollback app")
    check(partition==(build/"partitions.bin").read_bytes(),"partition changed")
    info=verify(build,profile,version+"-perf-none")
    app=(build/"firmware.bin").read_bytes()
    table=info["partition_table"]
    check(table["factory"]["offset"]==65536 and table["factory"]["bytes"]==3145728,"slot")
    catalog=json.loads((ROOT/"models/catalog/MODEL_CATALOG.json").read_text(encoding="utf8"))
    for row in catalog:
        file=(ROOT/row["local"]).read_bytes()
        check(len(file)==row["bytes"] and digest(file)==row["sha256"],row["id"])
        if row.get("adapter")==3:
            check(file in app,"missing embedded face detector")
        if (row.get("adapter") or 0)>3:
            check(bytes.fromhex(row["sha256"]) in app,"missing digest for "+row["id"])
    for key in ["CONFIG_ESP_CONSOLE_SECONDARY_NONE","CONFIG_ESPDL_COMPILE_STRIP","CONFIG_SPIRAM"]:
        check(key+"=y" in (ROOT/("sdkconfig.totet-s3-"+profile)).read_text().splitlines(),key)
    manifest=dict(version=info["version"],profile=profile,target="esp32s3",app_only=True,
        partition_sha256=digest(partition),rollback_sha256=rollback,flash_offsets={"firmware.bin":"0x10000"},
        files={"firmware.bin":{"sha256":digest(app),"bytes":len(app)}},slot_bytes=table["factory"]["bytes"])
    out=release/f"totet-{version}-{profile}-app-only.zip"
    files={"firmware.bin":app,"manifest.json":(json.dumps(manifest,indent=2)+"\n").encode(),
           "SHA256SUMS.txt":(digest(app)+"  firmware.bin\n").encode()}
    if not out.exists():
        with ZipFile(out,"x",ZIP_DEFLATED) as z:
            for key,val in files.items():z.writestr(key,val)
    with ZipFile(out) as z:
        check(set(z.namelist())==set(files) and all(z.read(k)==v for k,v in files.items()),"different package already exists")
    sha=digest(out.read_bytes())
    out.with_suffix(".zip.sha256").write_text(sha+"  "+out.name+"\n",encoding="ascii")
    print(json.dumps(dict(zip=out.name,sha256=sha,**manifest),indent=2))

if __name__=="__main__":package()
