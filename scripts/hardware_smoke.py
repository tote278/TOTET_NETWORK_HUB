"""Read-only TOTET board smoke checks. This tool never provisions or flashes a board."""
import argparse
import concurrent.futures
import getpass
import http.cookiejar
import ipaddress
import json
import math
import re
import secrets
import socket
import struct
import time
import urllib.error
import urllib.request
import warnings
from datetime import datetime, timezone
from pathlib import Path

PRIVATE = tuple(ipaddress.IPv4Network(network) for network in ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16"))
BOOT_PATTERNS = (
    (r"(ESP-ROM:esp32s3-[\w.-]+)", "rom"),
    (r"rst:0x([0-9a-fA-F]+)", "reset_reason"),
    (r"app_init: Project name:\s+([a-zA-Z0-9_.-]+)", "project"),
    (r"app_init: App version:\s+([a-zA-Z0-9_.+-]+)", "version"),
    (r"esp_psram: Found (\d+MB) PSRAM device", "psram"),
    (r"SPI Flash Size\s*:\s*(\d+[KMG]B)", "flash"),
    (r"\b(?:task_wdt|int_wdt):", "watchdog"),
    (r"Guru Meditation Error|CORRUPT HEAP|Stack canary watchpoint", "critical"),
)


def inspect_serial(port, seconds, verbose=False):
    import serial  # Reuse pyserial in PlatformIO's Python.
    started = time.monotonic()
    events = []
    with serial.Serial(baudrate=115200, timeout=0.25) as stream:
        stream.port = port
        stream.dtr = False
        stream.rts = False
        stream.open()
        while time.monotonic() - started < seconds:
            line = stream.readline(512).decode("ascii", errors="replace").strip()
            for pattern, kind in BOOT_PATTERNS:
                match = re.search(pattern, line)
                if match:
                    event = {"kind": kind, "value": match[1] if match.lastindex else kind}
                    events.append(event)
                    if verbose:
                        print(f"Serial evidence {kind}={event['value']}")
                    break
            if len(events) >= 128 or any(e["kind"] == "critical" for e in events):
                break
    return events


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs):
        return None


def prompt_password():
    with warnings.catch_warnings():
        warnings.simplefilter("error", getpass.GetPassWarning)
        try:
            return getpass.getpass("Hub administrator password: ")
        except getpass.GetPassWarning as error:
            raise OSError("A local terminal with hidden input is required") from error


class Api:
    def __init__(self, ip, deadline, port=80):
        authority = str(ip) if port == 80 else f"{ip}:{port}"
        self.url = f"http://{authority}/api/v1/"
        self.deadline = deadline
        self.opener = urllib.request.build_opener(urllib.request.ProxyHandler({}), NoRedirect(),
                                                   urllib.request.HTTPCookieProcessor(http.cookiejar.CookieJar()))

    def json(self, route, payload=None):
        remaining = self.deadline - time.monotonic()
        if remaining <= 0:
            raise TimeoutError("probe deadline")
        body = None if payload is None else json.dumps(payload).encode()
        request = urllib.request.Request(self.url + route, data=body,
                                         headers={"Content-Type": "application/json"} if body else {})
        # V0.2.1 took 10.09 s before login headers. Keep the ordinary API budget separate.
        response_budget = 15 if route in ("auth/login", "auth/setup") else 3
        with self.opener.open(request, timeout=min(remaining, response_budget)) as response:
            raw = bytearray()
            while True:
                if time.monotonic() >= self.deadline:
                    raise TimeoutError("HTTP response deadline")
                chunk = response.read1(4096)
                if not chunk:
                    return json.loads(raw)
                raw.extend(chunk)
                if len(raw) > 65536:
                    raise ValueError("response exceeds safe size")


def dns_query(name, record_type=1):
    labels = name.rstrip(".").encode("idna").split(b".")
    if not labels or any(not 1 <= len(label) <= 63 for label in labels):
        raise ValueError("Invalid DNS name")
    question = b"".join(bytes([len(label)]) + label for label in labels) + b"\0" + struct.pack(">HH", record_type, 1)
    if len(question) > 259:
        raise ValueError("DNS name exceeds wire limit")
    ident = secrets.randbits(16)
    return ident, struct.pack(">6H", ident, 0x0100, 1, 0, 0, 0) + question


def read_exact(connection, count, deadline):
    value = bytearray()
    while len(value) < count:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise TimeoutError("DNS frame deadline")
        connection.settimeout(remaining)
        chunk = connection.recv(count - len(value))
        if not chunk:
            raise ValueError("incomplete DNS frame")
        value.extend(chunk)
    return bytes(value)


def skip_name(wire, cursor):
    while cursor < len(wire):
        size = wire[cursor]
        if size == 0:
            return cursor + 1
        if size & 0xc0 == 0xc0 and cursor + 1 < len(wire):
            return cursor + 2
        if size > 63:
            break
        cursor += size + 1
    raise ValueError("invalid DNS name boundary")


def answer_summary(reply, record_type):
    questions, answers = struct.unpack_from(">HH", reply, 4)
    if questions != 1:
        raise ValueError("unexpected DNS question count")
    cursor = skip_name(reply, 12) + 4
    if cursor > len(reply):
        raise ValueError("truncated DNS question")
    count, ttl = 0, None
    for _ in range(answers):
        cursor = skip_name(reply, cursor)
        if cursor + 10 > len(reply):
            raise ValueError("truncated DNS record header")
        kind, klass, expiry, size = struct.unpack_from(">HHIH", reply, cursor)
        cursor += 10 + size
        if cursor > len(reply):
            raise ValueError("truncated DNS record data")
        if klass == 1 and kind == record_type and size == {1: 4, 28: 16}[record_type]:
            count += 1
            ttl = expiry if ttl is None else min(ttl, expiry)
    return count, ttl


def probe(ip, name, tcp, deadline, record_type=1):
    ident, query = dns_query(name, record_type)
    timeout = min(2, deadline - time.monotonic())
    if timeout <= 0:
        raise TimeoutError("DNS probe deadline")
    started = time.monotonic()
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM if tcp else socket.SOCK_DGRAM) as connection:
        connection.settimeout(timeout)
        connection.connect((str(ip), 53))
        if tcp:
            connection.sendall(struct.pack(">H", len(query)) + query)
            receive_deadline = min(deadline, started + timeout)
            size, = struct.unpack(">H", read_exact(connection, 2, receive_deadline))
            if size > 4096:
                raise ValueError("oversize TCP answer")
            reply = read_exact(connection, size, receive_deadline)
        else:
            connection.send(query)
            reply = connection.recv(4096)
    if len(reply) < 12:
        raise ValueError("short DNS answer")
    answer_id, flags = struct.unpack_from(">HH", reply)
    if answer_id != ident or not flags & 0x8000:
        raise ValueError("wrong DNS transaction")
    truncated = bool(flags & 0x0200)
    if reply[12:len(query)].lower() != query[12:].lower():
        raise ValueError("wrong DNS question")
    count, ttl = (0, None) if truncated else answer_summary(reply, record_type)
    return {"rcode": flags & 15, "truncated": truncated, "answer_count": count, "min_ttl": ttl,
            "latency_ms": round((time.monotonic() - started) * 1000, 3)}


def positive(sample):
    return sample.get("rcode") == 0 and not sample["truncated"] and sample["answer_count"] > 0


def observed_probe(ip, name, deadline, record_type=1):
    try:
        return probe(ip, name, False, deadline, record_type)
    except (OSError, ValueError) as error:
        return {"error": type(error).__name__}


def latency_summary(samples):
    values = sorted(sample["latency_ms"] for sample in samples)
    return {"samples": len(values), **{
        f"p{p}": values[math.ceil(p * len(values) / 100) - 1] for p in (50, 95, 99)
    }}


def run(args):
    deadline = time.monotonic() + (args.soak_hours * 3600 if args.soak_hours else args.deadline)
    checks = {}

    def result(name, status, evidence, expected=None):
        checks[name] = {"status": status, "expected": expected or name.replace("_", " "),
                        "actual": evidence, "evidence": evidence,
                        "timestamp": datetime.now(timezone.utc).astimezone().isoformat()}

    if args.port:
        try:
            events = inspect_serial(args.port, min(args.serial_seconds, args.deadline))
            result("serial_open", "PASS", {"port": args.port, "baud": 115200})
            result("boot_serial", "PASS" if events else "UNKNOWN", events)
            has_critical = any(e["kind"] in ("critical", "watchdog") for e in events)
            suspected_loop = sum(e["kind"] == "reset_reason" for e in events) >= 3
            result("watchdog_or_reset_loop", "FAIL" if has_critical or suspected_loop else "UNKNOWN",
                   "Recorded critical/reset evidence" if has_critical or suspected_loop else "Observation is bounded")
            if has_critical or suspected_loop:
                return checks
        except (ImportError, OSError, ValueError) as error:
            result("serial_open", "FAIL", type(error).__name__)

    if args.ip is None:
        result("device_api", "BLOCKED", "Board has no verified Hub IP for this run")
        result("dns_integration", "BLOCKED", "Requires a provisioned Hub, an operator-selected query and its IP")
        result("soak", "UNKNOWN", "Not run")
        return checks

    ip = args.ip
    api = Api(ip, deadline)
    try:
        session = api.json("auth/session")
        if session.get("mode") != "firmware":
            result("device_api", "FAIL", "Expected firmware mode")
            return checks
        if session.get("setup_required"):
            result("device_api", "BLOCKED", "Operator provisioning is required")
            return checks
        secret = prompt_password()
        if not args.soak_hours:
            deadline = api.deadline = time.monotonic() + args.deadline
        try:
            login = api.json("auth/login", {"password": secret})
            if not login.get("authenticated"):
                raise ValueError("device authentication failed")
        finally:
            del secret
        result("authentication", "PASS", "Admin login returned an authenticated session", "Admin login succeeds")
        status = api.json("system/status")
        expected = {"mode", "version", "hostname", "uptime_s", "heap_free_bytes", "heap_min_bytes",
                    "psram_total_bytes", "psram_free_bytes", "flash_total_bytes", "flash_app_bytes",
                    "reset_reason", "wifi", "modules"}
        if set(status) != expected or status["mode"] != "firmware":
            result("device_api", "FAIL", "system/status shape or mode differs from contract")
            return checks
        result("device_api", "PASS", {key: status[key] for key in sorted(expected - {"wifi", "modules", "mode", "hostname"})})
        size = status["flash_total_bytes"]
        psram = status["psram_total_bytes"]
        if args.profile == "n16r8":
            result("profile", "PASS" if size == 16 << 20 and psram >= 7 << 20 else "FAIL",
                   {"flash_bytes": size, "psram_heap_bytes": psram})
        else:
            result("profile", "PASS" if size and size >= 4 << 20 else "FAIL", {"flash_bytes": size})
        if checks["profile"]["status"] == "FAIL":
            return checks
        try:
            resources = api.json("system/resources")
        except urllib.error.HTTPError as error:
            if error.code != 404:
                raise
            result("resources", "UNKNOWN", "Firmware does not expose resource diagnostics")
        else:
            result("resources", "PASS", {key: resources[key] for key in
                   ("internal_free_bytes", "internal_min_bytes", "largest_internal_block_bytes", "dns_stack_min_bytes")})
        before = api.json("dns/stats")
        if not {"history", "history_allowed", "history_blocked", "upstream", "listening", "cache_hits"} <= before.keys():
            result("dns_contract", "FAIL", "Missing DNS counters")
            return checks
        result("dns_contract", "PASS", {"listening": before["listening"], "upstream": before["upstream"]})
    except (OSError, ValueError, KeyError, TypeError) as error:
        result("device_api", "FAIL", type(error).__name__)
        return checks

    if not args.name:
        result("dns_integration", "BLOCKED", "Pass an operator-selected test name")
        return checks
    if not before["listening"]:
        result("dns_integration", "BLOCKED", "DNS listener is offline")
        return checks

    responses = []
    sample_started = time.monotonic()
    try:
        responses.append(probe(ip, args.name, False, deadline))
        responses.append(probe(ip, args.name, True, deadline))
        with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:
            pending = [pool.submit(probe, ip, args.name, False, deadline) for _ in range(3)]
            responses.extend(task.result(timeout=3) for task in pending)
        elapsed = max(time.monotonic() - sample_started, 0.001)
        after = api.json("dns/stats")
        dns_ok = all(positive(sample) for sample in responses)
        result("dns_integration", "PASS" if dns_ok else "FAIL",
               {"udp": responses[0], "tcp": responses[1], "concurrent_udp": responses[2:],
                "completed_per_second_in_small_probe": round(len(responses) / elapsed, 2),
                "cache_hit_delta": after["cache_hits"] - before["cache_hits"]},
               "Positive A answers over UDP, TCP and three concurrent requests")
        if args.upstream:
            for record_type in (1, 28):
                upstream = observed_probe(args.upstream, args.name, deadline, record_type)
                hub = observed_probe(ip, args.name, deadline, record_type)
                result(f"forwarding_{'a' if record_type == 1 else 'aaaa'}",
                       ("PASS" if positive(hub) else "FAIL") if positive(upstream) else "UNKNOWN",
                       {"hub": hub, "upstream": upstream}, "A positive upstream answer also resolves through the Hub")
        if args.samples:
            paths = {"hub_repeated": ip}
            if args.upstream:
                paths["direct_upstream"] = args.upstream
            samples = {label: [] for label in paths}
            losses = dict.fromkeys(paths, 0)
            for _ in range(args.samples):
                for label, target in paths.items():
                    try:
                        sample = probe(target, args.name, False, deadline)
                        if positive(sample):
                            samples[label].append(sample)
                        else:
                            losses[label] += 1
                    except (OSError, ValueError):
                        losses[label] += 1
            for label in paths:
                if samples[label]:
                    actual = {**latency_summary(samples[label]), "unsuccessful": losses[label], "attempts": args.samples}
                    result(f"latency_{label}", "PASS" if not losses[label] else "FAIL", actual,
                           "Positive A responses for every latency sample")
                else:
                    result(f"latency_{label}", "UNKNOWN", {"attempts": args.samples, "successful": 0},
                           "At least one successful sample to compute percentiles")
        if args.blocked_name:
            answer = probe(ip, args.blocked_name, False, deadline)
            upstream = observed_probe(args.upstream, args.blocked_name, deadline) if args.upstream else None
            comparable = upstream is not None and positive(upstream)
            verdict = ("PASS" if answer["rcode"] == 3 else "FAIL") if comparable else "UNKNOWN"
            result("configured_blacklist", verdict, {"hub": answer, "upstream": upstream},
                   "Upstream returns a positive A answer and the Hub returns NXDOMAIN")
        if args.whitelisted_name:
            answer = probe(ip, args.whitelisted_name, False, deadline)
            result("configured_whitelist", "PASS" if positive(answer) else "FAIL", answer, "A positive A answer")
    except (OSError, ValueError, KeyError) as error:
        result("dns_integration", "FAIL", type(error).__name__)

    for name in ("upstream_timeout", "pause_resume", "nvs_power_loss"):
        result(name, "UNKNOWN", "Requires a separate controlled policy/fault fixture")
    if not args.soak_hours:
        result("soak", "UNKNOWN", "Not run")
        return checks
    if any(item["status"] == "FAIL" for item in checks.values()):
        result("soak", "BLOCKED", "Smoke checks failed")
        return checks

    last_uptime = status["uptime_s"]
    lowest_heap, count = status["heap_free_bytes"], 0
    min_largest, min_stack = None, None
    while time.monotonic() + 5 < deadline:
        try:
            health = api.json("system/status")
            resources = api.json("system/resources")
            uptime = health["uptime_s"]
            heap = health["heap_free_bytes"]
            largest, stack = resources["largest_internal_block_bytes"], resources["dns_stack_min_bytes"]
            min_largest = largest if min_largest is None else min(largest, min_largest)
            if stack is not None:
                min_stack = stack if min_stack is None else min(stack, min_stack)
            lowest_heap = min(lowest_heap, heap)
            if (uptime < last_uptime or heap < 32768 or largest < 8192 or
                    (stack is not None and stack < 512) or probe(ip, args.name, False, deadline)["rcode"] != 0):
                result("soak", "FAIL", {"samples": count, "uptime_s": uptime, "lowest_heap": lowest_heap,
                                      "min_largest_block": min_largest, "min_dns_stack": min_stack})
                return checks
            last_uptime, count = uptime, count + 1
        except (OSError, ValueError, KeyError) as error:
            result("soak", "FAIL", {"samples": count, "error_type": type(error).__name__})
            return checks
        time.sleep(max(0, min(60, deadline - time.monotonic())))
    result("soak", "PASS", {"samples": count, "hours": args.soak_hours, "lowest_heap": lowest_heap,
                           "min_largest_block": min_largest, "min_dns_stack": min_stack})
    return checks


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", help="Optional serial port for passive capture, for example COM20.")
    parser.add_argument("--serial-seconds", type=int, default=5, choices=range(1, 31), metavar="1..30")
    parser.add_argument("--ip", type=ipaddress.IPv4Address)
    parser.add_argument("--profile", choices=("base", "n16r8"), default="base")
    parser.add_argument("--name", help="Operator-selected DNS name expected to resolve positively.")
    parser.add_argument("--blocked-name")
    parser.add_argument("--whitelisted-name")
    parser.add_argument("--upstream", type=ipaddress.IPv4Address, help="Operator-selected direct IPv4 DNS reference")
    parser.add_argument("--samples", type=int, choices=range(0, 41), default=0, metavar="0..40")
    parser.add_argument("--deadline", type=int, choices=range(10, 121), default=45, metavar="10..120")
    parser.add_argument("--soak-hours", type=int, choices=(24, 48, 72))
    parser.add_argument("--authorize-soak", action="store_true")
    parser.add_argument("--output", type=Path, required=True, help="JSON report path; companion Markdown is also written.")
    args = parser.parse_args()
    if not (args.port or args.ip):
        parser.error("specify --port or --ip")
    if args.ip and not any(args.ip in subnet for subnet in PRIVATE):
        parser.error("--ip must be the Hub's private IPv4 address")
    if args.upstream and (args.upstream == args.ip or not args.name):
        parser.error("--upstream needs a test name and must differ from the Hub")
    if args.soak_hours and not (args.authorize_soak and args.ip and args.name):
        parser.error("soak requires explicit authorization, a provisioned Hub IP and a test domain")
    checks = run(args)
    report = {"at": datetime.now(timezone.utc).isoformat(), "checks": checks}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    lines = ["# TOTET hardware checks", "", "| Check | Result | Time | Expected | Actual |", "| --- | --- | --- | --- | --- |"]
    for name, mark in checks.items():
        body = json.dumps(mark["evidence"], ensure_ascii=False).replace("|", r"\|")
        lines.append(f"| {name} | {mark['status']} | {mark['timestamp']} | {mark['expected']} | {body} |")
    args.output.with_suffix(".md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(", ".join(f"{name}={entry['status']}" for name, entry in checks.items()))
    return int(any(entry["status"] == "FAIL" for entry in checks.values()))


if __name__ == "__main__":
    raise SystemExit(main())

