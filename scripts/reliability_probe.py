"""Measure an administrator login and low-rate concurrent traffic on the Hub."""
import argparse
import http.client
import json
import os
import secrets
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime, timezone
from http.cookies import SimpleCookie
from pathlib import Path

from scripts.blocklist_workflow import lan_ip
from scripts.hardware_smoke import positive, probe, prompt_password


class Hub:
    def __init__(self, address):
        self.address = str(lan_ip(address))
        self.cookie = ""
        self.csrf = ""

    def request(self, route, payload=None, *, headers=None, budget=4, kind="application/json"):
        connection = http.client.HTTPConnection(self.address, timeout=budget)
        started = time.perf_counter()
        times = {}
        try:
            connection.connect()
            connected = time.perf_counter()
            times["connect_ms"] = round((connected - started) * 1000, 3)
            fields = {"Content-Type": kind}
            if self.cookie:
                fields["Cookie"] = self.cookie
            if self.csrf:
                fields["X-CSRF-Token"] = self.csrf
            if headers:
                fields.update(headers)
            raw = json.dumps(payload).encode() if payload is not None and kind == "application/json" else payload
            connection.request("GET" if payload is None else "POST", "/api/v1/" + route, raw, fields)
            sent = time.perf_counter()
            times["send_ms"] = round((sent - connected) * 1000, 3)
            reply = connection.getresponse()
            received = time.perf_counter()
            times["wait_headers_ms"] = round((received - sent) * 1000, 3)
            body = reply.read(65537)
            if len(body) > 65536:
                raise ValueError("response limit")
            times["read_body_ms"] = round((time.perf_counter() - received) * 1000, 3)
            if timing_header := reply.getheader("Server-Timing"):
                times["server_timing"] = timing_header
            set_cookie = reply.getheader("Set-Cookie")
            return {"http": reply.status, **times}, json.loads(body), set_cookie
        except (OSError, ValueError, http.client.HTTPException) as error:
            return {"error": type(error).__name__, "elapsed_ms": round((time.perf_counter() - started) * 1000, 3), **times}, {}, None
        finally:
            connection.close()


def concurrent_samples(address, signal, protocol):
    rows = []
    for _ in range(12):
        if signal.is_set():
            break
        start = time.perf_counter()
        if protocol in ("udp", "tcp"):
            try:
                answer = probe(address, "example.com", protocol == "tcp", time.monotonic() + 2)
                row = {"positive": positive(answer), "elapsed_ms": round((time.perf_counter() - start) * 1000, 3)}
            except (OSError, ValueError) as error:
                row = {"error": type(error).__name__}
        else:
            row, _, _ = Hub(address).request("auth/session", budget=2)
        rows.append(row)
        signal.wait(0.3)
    return rows


def measure(hub, secret, report):
    done = threading.Event()
    with ThreadPoolExecutor(max_workers=3) as pool:
        http = pool.submit(concurrent_samples, hub.address, done, "http")
        dns = pool.submit(concurrent_samples, hub.address, done, "udp")
        dns_tcp = pool.submit(concurrent_samples, hub.address, done, "tcp")
        login, body, cookie = hub.request("auth/login", {"password": secret}, budget=15)
        done.set()
    report.update({"login": login, "http_during_login": http.result(), "dns_during_login": dns.result(),
                   "dns_tcp_during_login": dns_tcp.result()})
    report["old_three_second_budget_exceeded"] = login.get("wait_headers_ms", login.get("elapsed_ms", 0)) > 3000
    if login.get("http") != 200 or not body.get("authenticated") or not cookie:
        return
    sid = attach_session(hub, body, cookie)
    report["cookie"] = {"http_only": bool(sid["httponly"]), "same_site": sid["samesite"],
                        "path": sid["path"], "max_age": sid["max-age"]}
    report["csrf_missing"], _, _ = hub.request("auth/logout", {}, headers={"X-CSRF-Token": ""})
    report["origin_mismatch"], _, _ = hub.request("auth/logout", {}, headers={"Origin": "http://example.invalid"})
    report["host_default_port"], _, _ = hub.request("auth/session", headers={"Host": f"{hub.address}:80"})
    for route, fields in {
        "system/status": ("mode", "version", "psram_total_bytes", "psram_free_bytes", "reset_reason", "uptime_s"),
        "system/resources": ("internal_free_bytes", "internal_min_bytes", "largest_internal_block_bytes", "dns_stack_min_bytes"),
        "dns/stats": ("listening", "cache_hits", "upstream", "upstream_ip", "paused_s"),
        "dns/upstreams": ("source", "effective_primary", "effective_secondary"),
        "dns/blocklist": ("persistent", "compact_active", "imported_count", "compact_bytes_limit"),
    }.items():
        timing, payload, _ = hub.request(route)
        report[route] = {**timing, **{field: payload.get(field) for field in fields}}


def attach_session(hub, body, cookie):
    cookies = SimpleCookie(cookie)
    sid = cookies["totet_sid"]
    hub.cookie = f"totet_sid={sid.value}"
    hub.csrf = body["csrf"]
    return sid


def check_usb(port):
    from serial.tools.list_ports import comports

    serial_number = os.environ.get("TOTET_USB_SERIAL")
    if not serial_number or not any((p.device, p.vid, p.pid, p.serial_number) ==
                                    (port, 0x1a86, 0x55d3, serial_number) for p in comports()):
        raise RuntimeError("no match for the authorized TOTET USB bridge")


def reset_and_login(hub, secret, port, previous_uptime):
    import serial

    check_usb(port)
    with serial.Serial(baudrate=115200, timeout=0.2) as stream:
        stream.port = port
        stream.dtr = stream.rts = False
        stream.open()
        stream.rts = True
        time.sleep(0.1)
        stream.rts = False
    wait_and_login(hub, secret)
    state, info, _ = hub.request("system/status")
    if state.get("http") != 200 or info["uptime_s"] >= previous_uptime:
        raise RuntimeError("uptime did not show a verified reboot")


def wait_and_login(hub, secret):
    hub.csrf = hub.cookie = ""
    deadline = time.monotonic() + 25
    while time.monotonic() < deadline:
        response, data, _ = hub.request("auth/session", budget=2)
        if response.get("http") == 200 and data.get("mode") == "firmware" and not data.get("setup_required"):
            break
        time.sleep(0.75)
    else:
        raise RuntimeError("TOTET IP did not return after reboot")
    login, body, cookie = hub.request("auth/login", {"password": secret}, budget=15)
    if login.get("http") != 200 or not cookie or not body.get("authenticated"):
        raise RuntimeError("unable to authenticate after reboot")
    attach_session(hub, body, cookie)


def missing_ssid_fixture(hub, secret, port, local_client):
    from scripts.dns_board_validation import expect
    from scripts.hardware_boot_probe import collect

    check_usb(port)
    stats = expect(hub, "dns/stats")
    network = expect(hub, "system/status")["wifi"]
    if (network["state"] != "online" or network.get("pending") or stats.get("untracked_clients") or
            any(row.get("ip") not in (local_client, hub.address) for row in stats["clients"])):
        return {"status": "BLOCKED", "evidence": "DNS clients outside the local fixture, or Wi-Fi trial already active"}
    saved = expect(hub, "config")
    test_ssid = "TOTET-MISSING-" + secrets.token_hex(6)
    staged = expect(hub, "config", {"wifi_ssid": test_ssid, "wifi_password": secrets.token_hex(12)})
    events = collect(port, 60, reset=False)
    wait_and_login(hub, secret)
    after = expect(hub, "system/status")["wifi"]
    restored = expect(hub, "config") == saved
    reason = [event["value"] for event in events if event["kind"] == "wifi_disconnect_reason"]
    showed_ap = any(event["kind"] == "setup_ssid" for event in events)
    passed = (staged.get("wifi_trial") is True and restored and after.get("rolled_back") and
              after["state"] == "online" and showed_ap and bool(reason))
    return {"status": "PASS" if passed else "FAIL", "trial_staged": staged.get("wifi_trial"), "last_good_restored": restored,
            "rolled_back": after.get("rolled_back"), "wifi_state": after["state"], "saw_ap_on_uart": showed_ap,
            "disconnect_reasons": reason}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("address")
    parser.add_argument("output", type=Path)
    parser.add_argument("--policy-artifact", type=Path, help="Run reversible DNS policy tests with this 6005-rule artifact")
    parser.add_argument("--persistence-port", help="Optional authorized USB port for one readback reboot")
    parser.add_argument("--policy-only", action="store_true", help="Skip load stages and keep the reversible functional checks")
    parser.add_argument("--import-diagnosis", action="store_true", help="Measure normal TCI1 imports and retain failure timing")
    parser.add_argument("--wifi-fixture-client", help="Only run non-existent SSID rollback when DNS clients are this laptop/Hub")
    args = parser.parse_args()
    hub = Hub(args.address)
    first, body, _ = hub.request("auth/session")
    report = {"at": datetime.now(timezone.utc).astimezone().isoformat(), "ip": hub.address, "baseline": first}
    if first.get("http") != 200 or body.get("mode") != "firmware" or body.get("setup_required"):
        print("Expected a provisioned TOTET firmware instance.")
    else:
        secret = prompt_password()
        try:
            measure(hub, secret, report)
            if hub.cookie and args.policy_artifact:
                from scripts.dns_board_validation import diagnose_import, validate

                policy = report.setdefault("dns_validation", {})
                try:
                    reset = None if args.persistence_port is None else lambda uptime: reset_and_login(hub, secret, args.persistence_port, uptime)
                    backup = args.output.with_suffix(".policy-before.json")
                    if args.import_diagnosis:
                        diagnose_import(hub, args.policy_artifact, policy, backup, reset)
                    else:
                        validate(hub, args.policy_artifact, policy, backup, reset, benchmark=not args.policy_only,
                                 upstream_switch=report.get("system/status", {}).get("version") not in (None, "0.2.1"))
                except (OSError, RuntimeError, ValueError, KeyError) as error:
                    policy["error"] = str(error)
                if args.wifi_fixture_client and args.persistence_port and policy.get("policy_restored"):
                    try:
                        report["missing_ssid_fixture"] = missing_ssid_fixture(hub, secret, args.persistence_port, args.wifi_fixture_client)
                    except (OSError, RuntimeError, ValueError, KeyError) as error:
                        report["missing_ssid_fixture"] = {"status": "FAIL", "error": str(error)}
        finally:
            del secret
    args.output.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2))


if __name__ == "__main__":
    main()
