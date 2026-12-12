import argparse
import ipaddress
import re
import secrets
import threading
import time
from pathlib import Path
from urllib.parse import urlsplit

from flask import Flask, jsonify, request, send_from_directory

from scripts.build_blocklist import decode

from .dns import normalize
from .model import CUSTOM_CAPACITY, DEFAULT_CONFIG, DEVICES, IMPORT_BYTES, WIFI_NETWORKS, Hub, parse_rules
from .security import SESSION_SECONDS, Sessions, derive, new_credentials, text_size, valid_password

ROOT = Path(__file__).resolve().parents[1]
PREFIX = "/api/v1"
COOKIE = "totet_sid"
PUBLIC = {"auth/session", "auth/setup", "auth/login"}
UNAVAILABLE = {
    "GET": {"vision/status","vision/usb","vision/frame","vision/result","monitor/status", "iot/devices", "iot/peripherals", "iot/rgb", "robot/status", "ota/status"},
    "POST": {"vision/control","vision/chunk","network/scan", "wol/send"},
}


class ApiError(Exception):
    def __init__(self, status, code):
        self.status, self.code = status, code


def require(condition, status=400, code="invalid_input"):
    if not condition:
        raise ApiError(status, code)


def update_config(current, payload):
    require(set(payload) <= set(DEFAULT_CONFIG) | {"wifi_password"})
    require("wifi_password" not in payload or "wifi_ssid" in payload)
    next_config = current | {key: value for key, value in payload.items() if key in DEFAULT_CONFIG}
    hostname, ssid = next_config["hostname"], next_config["wifi_ssid"]
    require(isinstance(hostname, str) and re.fullmatch(r"[a-z0-9](?:[a-z0-9-]{0,30}[a-z0-9])?", hostname))
    require(0 <= text_size(ssid) <= 32)
    require(not ssid or ssid == current["wifi_ssid"] or "wifi_password" in payload)
    require(all(isinstance(next_config[key], bool) for key in ("dns_enabled", "dns_logging")))
    if "wifi_password" in payload:
        length = text_size(payload["wifi_password"])
        require(length == 0 or (ssid and 8 <= length <= 63))
    return next_config


def create_app(state_path=None):
    app = Flask(__name__, static_folder=None)
    app.config.update(MAX_CONTENT_LENGTH=2048, TRUSTED_HOSTS=["127.0.0.1", "localhost"])
    hub = Hub(Path(state_path) if state_path is not None else ROOT / ".local" / "simulator.json")
    sessions = Sessions()
    lock = threading.RLock()

    @app.after_request
    def response_headers(response):
        response.headers["X-Content-Type-Options"] = "nosniff"
        response.headers["Referrer-Policy"] = "no-referrer"
        response.headers["Content-Security-Policy"] = (
            "default-src 'self'; object-src 'none'; frame-ancestors 'none'; base-uri 'none'; "
            "img-src 'self' data:; style-src 'self'; connect-src 'self'")
        if request.path.startswith(PREFIX):
            response.headers["Cache-Control"] = "no-store"
        return response

    @app.errorhandler(ApiError)
    def api_error(error):
        return jsonify(error=error.code), error.status

    @app.errorhandler(413)
    def too_large(_error):
        return jsonify(error="request_too_large"), 413

    @app.errorhandler(OSError)
    def storage_error(error):
        app.logger.error("State write failed (%s)", type(error).__name__)
        return jsonify(error="storage_error"), 500

    @app.get("/")
    def dashboard():
        return send_from_directory(ROOT / "web", "index.html")

    @app.get("/<any(css,js):folder>/<path:name>")
    def assets(folder, name):
        return send_from_directory(ROOT / "web" / folder, name)

    def authenticate(route, payload):
        require(sessions.allowed(), 429, "rate_limited")
        password = payload.get("password")
        credentials = hub.data["credentials"]
        if route == "auth/setup":
            require(credentials is None, 409, "already_configured")
            require(valid_password(password))
            hub.save(hub.data | {"credentials": new_credentials(password)})
            hub.log("admin_configured")
        else:
            require(credentials is not None, 409, "setup_required")
            if not valid_password(password) or not secrets.compare_digest(derive(password, credentials["salt"]),
                                                                          credentials["digest"]):
                sessions.failed()
                raise ApiError(401, "invalid_password")
        token, csrf = sessions.open()
        response = jsonify(authenticated=True, setup_required=False, mode="simulation", csrf=csrf)
        response.set_cookie(COOKIE, token, max_age=SESSION_SECONDS, path=PREFIX,
                            httponly=True, samesite="Strict")
        return response

    def read(route, authenticated):
        if route == "auth/session":
            return {"authenticated": authenticated, "setup_required": hub.data["credentials"] is None,
                    "mode": "simulation", "csrf": sessions.csrf if authenticated else None}
        sources = {"system/status": hub.status, "system/health": lambda: {"state": "active", "mode": "simulation"},
                   "system/resources": lambda: {"internal_free_bytes": 293888, "internal_min_bytes": 267264,
                                               "largest_internal_block_bytes": None, "dns_stack_min_bytes": None},
                   "dns/stats": hub.stats, "dns/upstreams": hub.upstream_config, "dns/queries": lambda: {"items": list(hub.queries)},
                   "dns/blocklist": hub.blocklist, "network/devices": lambda: {"items": list(DEVICES)},
                   "wifi/scan": lambda: {"items": hub.scan_results, "in_progress": False},
                   "logs": lambda: {"items": list(hub.logs)}, "config": lambda: hub.data["config"],
                   "simulation/scenario": lambda: {"scenario": hub.scenario},
                   "storage/status": lambda: {"config": "file", "persistent": True}}
        if route in sources:
            return sources[route]()
        raise ApiError(404, "not_found")

    def mutate(route, payload):
        if route == "auth/logout":
            sessions.close()
            response = jsonify(ok=True)
            response.delete_cookie(COOKIE, path=PREFIX)
            return response
        if route == "system/reset":
            require(payload.get("confirm") is True)
            hub.save({"config": DEFAULT_CONFIG.copy(), "credentials": None, "rules": {"allow": [], "deny": []}})
            hub.reset_demo()
            sessions.close()
        elif route == "config":
            config = update_config(hub.data["config"], payload)
            hub.save(hub.data | {"config": config})
            if not config["dns_logging"]:
                hub.clear_query_history()
            if not config["dns_enabled"]:
                hub.pause_until = 0
            hub.log("configuration_saved")
            return config
        elif route in ("dns/whitelist", "dns/blacklist"):
            mode = payload.get("mode", "exact")
            require(mode in ("exact", "suffix"))
            try:
                domain = normalize(payload.get("domain"))
            except ValueError as error:
                raise ApiError(400, "invalid_input") from error
            bucket = "allow" if route.endswith("whitelist") else "deny"
            operation = payload.get("operation", "add")
            require(operation in ("add", "remove"))
            rules = hub.data["rules"]
            item = {"domain": domain, "mode": mode}
            candidate = [rule for rule in rules[bucket] if rule != item]
            if operation == "add":
                require(len(candidate) < CUSTOM_CAPACITY, 409, "rule_limit")
                candidate.append(item)
            hub.save(hub.data | {"rules": rules | {bucket: candidate}})
            hub.cache.clear()
            return hub.blocklist()
        elif route == "dns/blocklist/rollback":
            rules = hub.data["rules"].copy()
            require("compact" in rules, 409, "compact_not_active")
            del rules["compact"]
            hub.save(hub.data | {"rules": rules})
            hub.cache.clear()
            return hub.blocklist()
        elif route == "dns/upstreams":
            source = payload.get("source")
            require(source in ("dhcp", "manual"))
            addresses = [payload.get("primary"), payload.get("secondary")]
            for index, value in enumerate(addresses):
                if value is None:
                    continue
                require(isinstance(value, str))
                try:
                    address = ipaddress.IPv4Address(value)
                except ValueError as error:
                    raise ApiError(400, "invalid_input") from error
                require(0 < int(address) >> 24 < 224 and not address.is_loopback and
                        str(address) != hub.status()["wifi"]["ip"])
                addresses[index] = str(address)
            if source == "manual":
                require(addresses[0] is not None and addresses[0] != addresses[1])
            else:
                require(addresses == [None, None])
            hub.save(hub.data | {"manual_upstreams": addresses})
            hub.cache.clear()
            return hub.upstream_config()
        elif route == "dns/pause":
            value = payload.get("seconds")
            require(type(value) is int and 0 <= value <= 86400)
            hub.pause_until = time.monotonic() + value if value else 0
        elif route == "dns/cache/clear":
            hub.cache.clear()
            hub.log("dns_cache_cleared")
        elif route == "wifi/scan":
            now = time.monotonic()
            require(now - hub.last_scan >= 20, 429, "rate_limited")
            hub.last_scan = now
            hub.scan_results = [] if hub.scenario == "wifi_down" else WIFI_NETWORKS
            return {"items": hub.scan_results, "in_progress": False}
        elif route == "simulation/reset":
            hub.reset_demo()
        elif route == "simulation/scenario":
            scenario = payload.get("scenario")
            require(scenario in ("normal", "wifi_down", "upstream_down"))
            if hub.scenario != scenario and "wifi_down" in (hub.scenario, scenario):
                hub.cache.clear()
            hub.scenario = scenario
            hub.last_latency = 18 if scenario == "normal" else None
            hub.log(scenario)
        elif route == "simulation/query":
            try:
                return hub.query(payload.get("domain"), payload.get("type", "A"),
                                 payload.get("client_ip", "192.168.1.101"))
            except ValueError as error:
                raise ApiError(400, "invalid_input") from error
        else:
            raise ApiError(404, "not_found")
        return {"ok": True}

    @app.route(PREFIX + "/<path:route>", methods=["GET", "POST"])
    def api(route):
        with lock:
            authenticated = sessions.valid(request.cookies.get(COOKIE))
            require(authenticated or route in PUBLIC, 401, "authentication_required")
            if request.method == "POST":
                origin = request.headers.get("Origin")
                if origin:
                    parsed = urlsplit(origin)
                    require(parsed.scheme == request.scheme and parsed.netloc == request.host,
                            403, "origin_rejected")
                require(request.headers.get("Sec-Fetch-Site") != "cross-site", 403, "origin_rejected")
                enrollment = route in ("auth/setup", "auth/login")
                if not enrollment:
                    csrf = request.headers.get("X-CSRF-Token", "")
                    require(authenticated and csrf.isascii() and secrets.compare_digest(csrf, sessions.csrf),
                            403, "csrf_rejected")
                if route == "dns/blocklist/compact":
                    require(request.mimetype == "application/octet-stream", 415, "binary_required")
                    request.max_content_length = 32768
                    raw = request.get_data(cache=False)
                    require(len(raw) == request.content_length or request.content_length is None)
                    try:
                        compact = decode(raw)
                    except ValueError as error:
                        raise ApiError(400, "invalid_input") from error
                    imported = [{"domain": name, "mode": "suffix" if flags & 2 else "exact"}
                                for name, flags in compact.items()]
                    hub.save(hub.data | {"rules": hub.data["rules"] | {"compact": imported}})
                    hub.cache.clear()
                    return hub.blocklist()
                if route == "dns/blocklist/update":
                    require(request.mimetype == "text/plain", 415, "text_required")
                    request.max_content_length = IMPORT_BYTES
                    raw = request.get_data(cache=False)
                    require(len(raw) == request.content_length or request.content_length is None)
                    try:
                        imported = parse_rules(raw.decode("ascii"))
                    except ValueError as error:
                        raise ApiError(400, "invalid_input") from error
                    except OverflowError as error:
                        raise ApiError(409, "rule_limit") from error
                    rules = hub.data["rules"] | {"imported": imported}
                    rules.pop("compact", None)
                    hub.save(hub.data | {"rules": rules})
                    hub.cache.clear()
                    return hub.blocklist()
                require(request.is_json, 415, "json_required")
                payload = request.get_json(silent=True)
                require(isinstance(payload, dict))
                if enrollment:
                    return authenticate(route, payload)
            if route in UNAVAILABLE[request.method]:
                raise ApiError(501, "not_implemented")
            return read(route, authenticated) if request.method == "GET" else mutate(route, payload)

    return app


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="TOTET Network Hub simulator")
    parser.add_argument("--port", type=int, default=8765)
    parser.add_argument("--state", type=Path)
    args = parser.parse_args()
    create_app(args.state).run(host="127.0.0.1", port=args.port, debug=False, use_reloader=False)

