import gzip
import sys
from pathlib import Path

ASSETS = (
    ("/", "index.html", "text/html"),
    ("/css/dashboard.css", "css/dashboard.css", "text/css"),
    ("/js/dashboard.js", "js/dashboard.js", "text/javascript"),
)


def encode_assets(source, output):
    lines = ['#include "web_assets.h"']
    for index, (_, relative, _) in enumerate(ASSETS):
        content = gzip.compress((source / relative).read_bytes(), compresslevel=9, mtime=0)
        lines.append(f"static const unsigned char asset_{index}[] = {{")
        for offset in range(0, len(content), 16):
            lines.append("    " + ", ".join(f"0x{byte:02x}" for byte in content[offset:offset+16]) + ",")
        lines.append("};")
    lines.append("const hub_asset_t hub_assets[3] = {")
    for index, (path, _, mime) in enumerate(ASSETS):
        lines.append(f'    {{"{path}", "{mime}; charset=utf-8", asset_{index}, sizeof(asset_{index})}},')
    lines.append("};")
    rendered = "\n".join(lines) + "\n"
    if not output.is_file() or output.read_text(encoding="ascii") != rendered:
        output.write_text(rendered, encoding="ascii")


if __name__ == "__main__":
    encode_assets(Path(sys.argv[1]), Path(sys.argv[2]))

