import ipaddress
import json
import math
import os
import tempfile
import time
from collections import Counter, deque
from pathlib import Path

from .dns import Cache, matches, normalize

VERSION = (Path(__file__).resolve().parents[1] / "VERSION").read_text().strip()
DEFAULT_CONFIG = {"hostname": "totet-hub", "wifi_ssid": "", "dns_logging": True, "dns_enabled": True}
IMPORT_BYTES = 8192
IMPORT_CAPACITY = 256
CUSTOM_CAPACITY = 48
MODULES = {"system": "active", "wifi": "active", "security": "active",
           "dns": "simulated", "network_devices": "simulated", "storage": "active",
           "wifi_analyzer": "simulated", "wol": "not_implemented",
           "monitor": "not_implemented", "iot": "not_implemented",
           "robot": "not_implemented", "ota": "not_implemented"}
DEVICES = (
    {"name": "workstation", "ip": "192.168.1.101", "status": "online"},
    {"name": "raspberry-pi", "ip": "192.168.1.102", "status": "online"},
    {"name": "sensor-node", "ip": "192.168.1.103", "status": "unknown"},
    {"name": "lab-laptop", "ip": "192.168.1.104", "status": "online"},
)
WIFI_NETWORKS = [
    {"ssid": "TOTET-LAB", "bssid": "02:00:00:00:00:01", "rssi_dbm": -52, "channel": 6, "security": "WPA2"},
    {"ssid": "LAB-GUEST", "bssid": "02:00:00:00:00:02", "rssi_dbm": -68, "channel": 11, "security": "WPA2/WPA3"},
]
HISTORY = [36, 39, 30, 50, 44, 53, 41, 64, 54, 73, 62, 78, 70, 94, 83, 109, 85, 102, 75, 89, 104, 95, 114, 102]
RULES = [
    {"domain": "ads.example.test", "mode": "suffix"},
    {"domain": "metrics.example.test", "mode": "suffix"},
    {"domain": "tracker.example.test", "mode": "exact"},
]


def parse_rules(text):
    seen = {}
    count = 0
    for line in text.split("\n"):
        value = line.strip(" \t\r")
        if not value or value.startswith("#"):
            continue
        count += 1
        if count > IMPORT_CAPACITY:
            raise OverflowError("rule limit")
        suffix = value.startswith("*.")
        domain = normalize(value[2:] if suffix else value)
        seen[(domain, suffix)] = {"domain": domain, "mode": "suffix" if suffix else "exact"}
    return [seen[key] for key in sorted(seen)]


class Hub:
    def __init__(self, path):
        self.path = path
        self.started = time.monotonic()
        self.data = {"config": DEFAULT_CONFIG.copy(), "credentials": None, "rules": {"allow": [], "deny": []}}
        if path.is_file():
            self.data = json.loads(path.read_text(encoding="utf-8"))
        self.reset_demo()

    def save(self, candidate):
        self.path.parent.mkdir(parents=True, exist_ok=True)
        temporary = None
        try:
            with tempfile.NamedTemporaryFile(mode="w", encoding="utf-8", dir=self.path.parent, delete=False) as handle:
                temporary = Path(handle.name)
                json.dump(candidate, handle, ensure_ascii=False)
                handle.flush()
                os.fsync(handle.fileno())
            os.replace(temporary, self.path)
        finally:
            if temporary is not None:
                temporary.unlink(missing_ok=True)
        self.data = candidate

    def reset_demo(self):
        self.scenario = "normal"
        self.scan_results = []
        self.last_scan = float("-inf")
        self.total = 12846
        self.blocked = 3164
        self.hits = 7128
        self.errors = 0
        self.last_latency = 18
        self.pause_until = 0
        self.history = deque(HISTORY, maxlen=24)
        self.history_blocked = deque([value // 4 for value in HISTORY], maxlen=24)
        self.history_allowed = deque([value - blocked for value, blocked in zip(HISTORY, self.history_blocked)], maxlen=24)
        self.cache = Cache(64)
        self.queries = deque(maxlen=64)
        self.logs = deque(maxlen=64)
        self.top = Counter({"ads.example.test": 1428, "metrics.example.test": 1036,
                            "tracker.example.test": 700} if self.data["config"]["dns_logging"] else {})
        self.clients = {}
        self.untracked_clients = 0
        self.log("simulation_started")

    def clear_query_history(self):
        self.queries.clear()
        self.clients.clear()
        self.top.clear()
        self.untracked_clients = 0

    def log(self, event):
        self.logs.appendleft({"uptime_s": self.uptime(), "event": event})

    def uptime(self):
        return 84_300 + int(time.monotonic() - self.started)

    def status(self):
        online = self.scenario != "wifi_down"
        cfg = self.data["config"]
        return {"mode": "simulation", "version": VERSION, "hostname": cfg["hostname"],
                "uptime_s": self.uptime(), "heap_free_bytes": 293888, "heap_min_bytes": 267264,
                "psram_total_bytes": 8388608, "psram_free_bytes": 6461104,
                "flash_total_bytes": 16777216, "flash_app_bytes": 1321206, "reset_reason": "power_on",
                "wifi": {"state": "online" if online else "offline", "ssid": cfg["wifi_ssid"] or "TOTET-LAB",
                         "ip": "192.168.1.26" if online else None, "rssi_dbm": -52 if online else None,
                         "phase": "online" if online else "recovery", "ap_active": not online, "power_save": None,
                         "pending": False, "rolled_back": False, "disconnect_reason": None},
                "modules": MODULES}

    def upstream_config(self):
        primary, secondary = self.data.get("manual_upstreams", (None, None))
        online = self.scenario != "wifi_down"
        return {"source": "manual" if primary else "dhcp", "primary": primary, "secondary": secondary,
                "effective_primary": (primary or "192.168.1.1") if online else None,
                "effective_secondary": secondary if online else None}

    def stats(self):
        now = time.monotonic()
        state = {"normal": "online", "upstream_down": "offline", "wifi_down": "unknown"}[self.scenario]
        return {"total": self.total, "blocked": self.blocked, "cache_hits": self.hits,
                "upstream_errors": self.errors, "latency_ms": self.last_latency,
                "upstream": state, "upstream_ip": self.upstream_config()["effective_primary"] if state == "online" else None,
                "forwarding_loops": 0, "cache_only": state == "offline" and bool(self.cache.count(now=now)),
                "history": list(self.history), "history_allowed": list(self.history_allowed),
                "history_blocked": list(self.history_blocked), "clients": list(self.clients.values()),
                "top_blocked": [{"domain": name, "count": count} for name, count in self.top.most_common(5)],
                "malformed": 0, "dropped": 0, "tcp_fallback_errors": 0, "untracked_clients": self.untracked_clients,
                "cache_entries": self.cache.count(now=now), "cache_capacity": self.cache.capacity, "cache_bytes": None,
                "listening": self.scenario != "wifi_down", "enabled": self.data["config"]["dns_enabled"],
                "paused_s": max(0, math.ceil(self.pause_until - now))}

    def imported_rules(self):
        return self.data["rules"].get("compact", self.data["rules"].get("imported", RULES))

    def blocklist(self):
        rules = self.data["rules"]
        imported = self.imported_rules()
        return {"built_in": imported[:32], "allow": rules["allow"], "deny": rules["deny"],
                "imported_count": len(imported), "import_limit": IMPORT_CAPACITY, "import_bytes_limit": IMPORT_BYTES,
                "compact_active": "compact" in rules, "compact_bytes_limit": 32768,
                "indexed_bytes": None, "persistent": True}

    def query(self, domain, qtype, ip="192.168.1.101"):
        domain = normalize(domain)
        if qtype not in ("A", "AAAA", "HTTPS", "TXT", "MX") or not isinstance(ip, str):
            raise ValueError("query")
        ip = str(ipaddress.IPv4Address(ip))
        key = (domain, qtype)
        config = self.data["config"]
        rules = self.data["rules"]
        self.total += 1
        now = time.monotonic()
        allowed = any(matches(domain, item["domain"], item["mode"]) for item in rules["allow"])
        blocked = config["dns_enabled"] and now >= self.pause_until and not allowed and any(
            matches(domain, item["domain"], item["mode"]) for item in self.imported_rules() + rules["deny"])
        if blocked:
            self.blocked += 1
            self.history_blocked[-1] += 1
            if config["dns_logging"] and (domain in self.top or len(self.top) < 16):
                self.top[domain] += 1
            result, latency = "blocked", None
        elif self.cache.get(key, now=now):
            self.hits += 1
            result, latency = "cached", None
        elif self.scenario != "normal":
            self.errors += 1
            self.last_latency = None
            result, latency = "upstream_error", None
        else:
            self.cache.put(key, True, 60, now=now)
            self.last_latency = 18
            result, latency = "allowed", 18
        self.history[-1] += 1
        if result in ("allowed", "cached"):
            self.history_allowed[-1] += 1
        item = {"domain": domain, "type": qtype, "result": result, "client_ip": ip,
                "latency_ms": latency, "uptime_s": self.uptime()}
        if config["dns_logging"]:
            self.queries.appendleft(item)
            if ip in self.clients or len(self.clients) < 24:
                client = self.clients.setdefault(ip, {"ip": ip, "total": 0, "blocked": 0})
                client["total"] += 1
                client["blocked"] += blocked
            else:
                self.untracked_clients += 1
        return item

