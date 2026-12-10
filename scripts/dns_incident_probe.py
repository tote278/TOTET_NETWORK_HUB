"""Compare ordinary DNS traffic on explicit resolvers without modifying Windows."""
import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import ipaddress
import json
from pathlib import Path
import socket
import struct
import time

from scripts.hardware_smoke import dns_query, read_exact, skip_name


DEFAULT_NAMES = (
    "www.facebook.com", "graph.facebook.com", "edge-mqtt.facebook.com", "static.xx.fbcdn.net",
    "www.youtube.com", "youtubei.googleapis.com", "i.ytimg.com", "redirector.googlevideo.com",
    "chatgpt.com", "cdn.oaistatic.com", "www.google.com", "truyenqqko.com", "goctruyentranhvui41.com",
)


def query(server, name, qtype=1, tcp=False, edns=0, timeout=2.0):
    ident, payload = dns_query(name, qtype)
    if edns:
        payload = payload[:10] + b"\0\1" + payload[12:]
        payload += struct.pack("!BHHIH", 0, 41, edns, 0, 0)
    started = time.perf_counter()
    end = time.monotonic() + timeout
    result = {"name": name, "type": qtype, "tcp": tcp, "edns": edns}
    try:
        family = socket.AF_INET
        with socket.socket(family, socket.SOCK_STREAM if tcp else socket.SOCK_DGRAM) as client:
            client.settimeout(timeout)
            client.connect((server, 53))
            if tcp:
                client.sendall(struct.pack("!H", len(payload)) + payload)
                size, = struct.unpack("!H", read_exact(client, 2, end))
                if not 12 <= size <= 4096:
                    raise ValueError("unexpected TCP DNS size")
                reply = read_exact(client, size, end)
            else:
                client.send(payload)
                reply = client.recv(4096)
        key, flags, qd, an, ns, ar = struct.unpack_from("!6H", reply)
        question_end = skip_name(reply, 12) + 4
        question = payload[12:skip_name(payload, 12)+4]
        if key != ident or not flags & 0x8000 or qd != 1 or reply[12:question_end].lower() != question.lower():
            raise ValueError("unexpected DNS response")
        result.update(rcode=flags & 15, tc=bool(flags & 0x0200), bytes=len(reply), answers=an,
                      types={}, addresses=[], opt=False)
        if not result["tc"]:
            pos = question_end
            for index in range(an + ns + ar):
                pos = skip_name(reply, pos)
                rrtype, klass, ttl, length = struct.unpack_from("!HHIH", reply, pos)
                pos += 10
                if pos + length > len(reply):
                    raise ValueError("incomplete DNS record")
                if index < an:
                    key = str(rrtype)
                    result["types"][key] = result["types"].get(key, 0) + 1
                    if klass == 1 and ((rrtype, length) in ((1, 4), (28, 16))):
                        result["addresses"].append(str(ipaddress.ip_address(reply[pos:pos+length])))
                if rrtype == 41:
                    result["opt"] = True
                    result["rcode"] |= (ttl >> 24) << 4
                pos += length
    except (OSError, ValueError, struct.error) as exc:
        result["error"] = type(exc).__name__
    result["ms"] = round((time.perf_counter() - started) * 1000, 3)
    return result


def summary(results):
    n = len(results)
    ordered = sorted(row["ms"] for row in results)
    statuses = Counter(row.get("error") or str(row.get("rcode")) for row in results)
    return {"samples": n, "statuses": dict(statuses), "p50_ms": ordered[(n-1)//2],
            "p95_ms": ordered[(95*n+99)//100-1], "max_ms": ordered[-1]}


def run(resolver, names):
    cases = [(name, qtype, tcp, edns) for name in names for qtype in (1, 28)
             for tcp, edns in ((False, 0), (False, 1232), (True, 0))]
    matrix = [query(resolver, *case) for case in cases]
    extra = [query(resolver, "www.facebook.com", 5), query(resolver, "www.youtube.com", 5),
             query(resolver, "no-such-host-totet.invalid"), query(resolver, "org", 48, edns=512),
             query(resolver, "org", 48, tcp=True, edns=512)]

    def burst(name):
        rows = []
        for _ in range(8):
            rows.append(query(resolver, name, edns=1232))
            time.sleep(0.1)
        return rows

    with ThreadPoolExecutor(max_workers=3) as pool:
        concurrent = [row for batch in pool.map(burst, names[:3]) for row in batch]
    return {"matrix": matrix, "extra": extra, "concurrent": concurrent,
            "matrix_summary": summary(matrix), "concurrent_summary": summary(concurrent)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--hub", required=True)
    parser.add_argument("--control", required=True)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--name", action="append")
    args = parser.parse_args()
    for target in (args.hub, args.control):
        ipaddress.IPv4Address(target)
    names = tuple((args.name or DEFAULT_NAMES)[:24])
    with ThreadPoolExecutor(max_workers=2) as pool:
        hub = pool.submit(run, args.hub, names)
        control = pool.submit(run, args.control, names)
        report = {"hub": hub.result(), "control": control.result()}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    for label, data in report.items():
        print(label, json.dumps({"matrix": data["matrix_summary"], "concurrent": data["concurrent_summary"]}))


if __name__ == "__main__":
    main()
