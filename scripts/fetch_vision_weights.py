"""Fetch the ESP-DL inputs pinned by the existing Vision build."""
import argparse
import hashlib
import json
from pathlib import Path
from urllib.request import urlopen

ROOT = Path(__file__).resolve().parents[1]


def verify(data, item):
    return len(data) == item["bytes"] and hashlib.sha256(data).hexdigest() == item["sha256"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--all-espdl", action="store_true", help="fetch all 22 cataloged ESP-DL weights")
    args = parser.parse_args()
    catalog = json.loads((ROOT/"models/catalog/MODEL_CATALOG.json").read_text(encoding="utf-8"))
    items = [item for item in catalog if item["runtime"].startswith("ESP-DL") and
             (args.all_espdl or item.get("adapter"))]
    for item in items:
        path = ROOT/item["local"]
        if path.is_file():
            if not verify(path.read_bytes(),item):
                raise SystemExit("Checksum mismatch in existing file: "+item["local"])
        else:
            with urlopen(item["source"],timeout=45) as source:
                data = source.read(item["bytes"]+1)
            if not verify(data,item):
                raise SystemExit("Downloaded file failed verification: "+item["id"])
            path.parent.mkdir(parents=True,exist_ok=True)
            path.write_bytes(data)
        print(item["id"]+" SHA-256 OK")


if __name__ == "__main__":
    main()
