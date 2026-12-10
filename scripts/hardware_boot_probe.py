"""Record only recognized boot evidence from an explicitly selected serial port."""
import argparse
import json
import re
import time
from datetime import datetime, timezone
from pathlib import Path

from scripts.hardware_smoke import BOOT_PATTERNS


PATTERNS = BOOT_PATTERNS + (
    (r"boot: ESP-IDF ([\w.+-]+) 2nd stage bootloader", "bootloader"),
    (r"app_init: ESP-IDF:\s+([\w.+-]+)", "esp_idf"),
    (r"spiram: Adding pool of (\d+K) of PSRAM memory", "psram_heap_pool"),
    (r"esp_psram: Adding pool of (\d+K) of PSRAM memory", "psram_heap_pool"),
    (r"esp_psram: SPI SRAM memory test OK", "psram_memory_test"),
    (r"phy_init: phy_version", "wifi_phy"),
    (r"wifi:mode : softAP", "wifi_ap"),
    (r"DHCP server started on interface WIFI_AP_DEF with IP: (\d+\.\d+\.\d+\.\d+)", "ap_dhcp"),
    (r"TOTET setup Wi-Fi: (TOTET-SETUP-[0-9A-F]{4})", "setup_ssid"),
    (r"^TOTET STA IPv4: ((?:[0-9]{1,3}\.){3}[0-9]{1,3})$", "sta_ipv4"),
    (r"\btotet: Flash: [0-9]+; PSRAM heap: ([0-9]+); reset:", "usable_psram_bytes"),
    (r"\btotet_wifi: STA disconnected, reason=([0-9]+)", "wifi_disconnect_reason"),
    (r"totet: Configuration unavailable \(([A-Z0-9_]+)\)", "config_error"),
    (r"totet: DNS service could not start", "dns_error"),
    (r"main_task: Returned from app_main\(\)", "app_main_returned"),
)


def now():
    return datetime.now(timezone.utc).astimezone().isoformat(timespec="milliseconds")


def collect(port, seconds, reset):
    import serial

    events = []
    discarded_partial = False
    with serial.Serial(baudrate=115200, timeout=0.25) as stream:
        stream.port = port
        stream.dtr = False
        stream.rts = False
        stream.open()
        stream.reset_input_buffer()
        if reset:
            stream.rts = True
            time.sleep(0.1)
            stream.rts = False
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            raw = stream.readline(512)
            if not raw:
                continue
            if not raw.endswith(b"\n") or discarded_partial:
                discarded_partial = not raw.endswith(b"\n")
                continue
            line = raw.decode("ascii", errors="replace")
            for pattern, kind in PATTERNS:
                match = re.search(pattern, line)
                if match:
                    events.append({
                        "time": now(), "kind": kind,
                        "value": match[1] if match.lastindex else True,
                    })
                    break
    return events


def display_setup_key(port):
    import serial

    print(f"TOTET setup on {port}. Pair from your phone and keep this key private.")
    ssid = key = None
    with serial.Serial(baudrate=115200, timeout=0.25) as stream:
        stream.port = port
        stream.dtr = False
        stream.rts = False
        stream.open()
        stream.reset_input_buffer()
        stream.rts = True
        time.sleep(0.1)
        stream.rts = False
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline and not (ssid and key):
            line = stream.readline(512).decode("ascii", errors="replace").strip()
            if match := re.fullmatch(r"TOTET setup Wi-Fi: (TOTET-SETUP-[0-9A-F]{4})", line):
                ssid = match[1]
            if match := re.fullmatch(r"(?:One-boot|Recovery) WPA2 key: ([0-9a-f]{12,32})", line):
                key = match[1]
    if ssid and key:
        print(f"\nWi-Fi network: {ssid}\nWPA2 key: {key}\nOpen http://192.168.4.1/ after joining.\n")
    else:
        print("No setup key was captured. The board may already be provisioned.")
    input("Press Enter to close this window. ")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("port")
    cli.add_argument("--reset", action="store_true")
    cli.add_argument("--seconds", type=int, default=25, choices=range(3, 61), metavar="3..60")
    mode = cli.add_mutually_exclusive_group(required=True)
    mode.add_argument("--output", type=Path)
    mode.add_argument("--show-setup-key-locally", action="store_true")
    args = cli.parse_args()
    if args.show_setup_key_locally:
        if not args.reset:
            cli.error("showing a new one-boot key requires --reset")
        display_setup_key(args.port)
        return
    started = now()
    events = collect(args.port, args.seconds, args.reset)
    evidence = {"started": started, "ended": now(), "port": args.port,
                "reset_requested": args.reset, "events": events}
    args.output.write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(evidence, indent=2))


if __name__ == "__main__":
    main()

