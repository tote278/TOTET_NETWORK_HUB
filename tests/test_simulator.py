import tempfile
import unittest
from pathlib import Path

from simulator.app import create_app
from simulator.dns import normalize, matches, Cache

PASSWORD = "A test password!"
ROOT = "/api/v1"


class RulesTest(unittest.TestCase):
    def test_domain_normalization_and_boundaries(self):
        self.assertEqual(normalize(" eXample.Test. "), "example.test")
        for invalid in ("", "a..test", "-a.test", "a.*.test", "☃.test", "x" * 64 + ".test"):
            with self.assertRaises(ValueError):
                normalize(invalid)
        self.assertTrue(matches("x.example.test", "example.test", "suffix"))
        self.assertFalse(matches("badexample.test", "example.test", "suffix"))
        self.assertFalse(matches("x.example.test", "example.test", "exact"))

    def test_cache_expiry_and_eviction(self):
        cache = Cache(2)
        cache.put("one", 1, 2, now=1)
        cache.put("two", 2, 10, now=1)
        self.assertEqual(cache.get("one", now=2), 1)
        cache.put("three", 3, 10, now=2)
        self.assertIsNone(cache.get("two", now=2))
        self.assertIsNone(cache.get("one", now=3))
        self.assertEqual(cache.get("three", now=3), 3)


class APITest(unittest.TestCase):
    def setUp(self):
        self.folder = tempfile.TemporaryDirectory()
        self.addCleanup(self.folder.cleanup)
        self.path = Path(self.folder.name) / "state.json"
        self.app = create_app(self.path)
        self.client = self.app.test_client()

    def post(self, endpoint, payload, csrf=None):
        return self.client.post(ROOT + endpoint, json=payload,
                                headers={"X-CSRF-Token": csrf} if csrf else {})

    def start(self):
        response = self.post("/auth/setup", {"password": PASSWORD})
        self.assertEqual(response.status_code, 200)
        return response.json["csrf"]

    def test_vision_auth_and_no_simulated_camera(self):
        for route in ("frame","result","status","usb"):
            self.assertEqual(self.client.get(ROOT+"/vision/"+route).status_code,401)
        csrf=self.start()
        self.assertEqual(self.post("/vision/control",{"command":"start"}).status_code,403)
        self.assertEqual(self.post("/vision/control",{"command":"start"},csrf).status_code,501)
        self.assertEqual(self.client.get(ROOT+"/vision/frame").status_code,501)

    def test_session_csrf_and_persistence(self):
        self.assertTrue(self.client.get(ROOT + "/auth/session").json["setup_required"])
        self.assertEqual(self.client.get(ROOT + "/system/status").status_code, 401)
        csrf = self.start()
        self.assertNotIn(PASSWORD, self.path.read_text())
        self.assertEqual(self.post("/auth/setup", {"password": PASSWORD}).status_code, 409)
        self.assertEqual(self.post("/config", {"hostname": "totet-lab"}).status_code, 403)
        self.assertEqual(self.post("/config", {"hostname": "bad-name-"}, csrf).status_code, 400)
        self.assertEqual(self.post("/config", {"hostname": "totet-lab"}, csrf).status_code, 200)
        self.assertEqual(self.post("/auth/logout", {}, csrf).status_code, 200)
        self.assertEqual(self.client.get(ROOT + "/system/status").status_code, 401)
        reopened = create_app(self.path).test_client()
        self.assertEqual(reopened.post(ROOT + "/auth/login", json={"password": PASSWORD}).status_code, 200)
        self.assertEqual(reopened.get(ROOT + "/config").json["hostname"], "totet-lab")

    def test_scenarios_dns_privacy_and_recovery(self):
        csrf = self.start()
        self.assertEqual(self.post("/dns/whitelist", {"domain": "ads.example.test", "mode": "suffix"}, csrf).status_code, 200)
        query = {"domain": "video.ads.example.test"}
        self.assertEqual(self.post("/simulation/query", query, csrf).json["result"], "allowed")
        self.assertEqual(self.post("/simulation/query", query, csrf).json["result"], "cached")
        self.assertEqual(self.post("/dns/cache/clear", {}, csrf).status_code, 200)
        self.assertEqual(self.post("/simulation/scenario", {"scenario": "upstream_down"}, csrf).status_code, 200)
        self.assertEqual(self.post("/simulation/query", query, csrf).json["result"], "upstream_error")
        self.assertEqual(self.post("/simulation/scenario", {"scenario": "wifi_down"}, csrf).status_code, 200)
        self.assertEqual(self.client.get(ROOT + "/system/status").json["wifi"]["state"], "offline")
        self.assertEqual(self.post("/simulation/scenario", {"scenario": "normal"}, csrf).status_code, 200)
        self.assertEqual(self.post("/config", {"dns_logging": False}, csrf).status_code, 200)
        self.assertEqual(self.post("/simulation/query", query, csrf).json["result"], "allowed")
        self.assertEqual(self.client.get(ROOT + "/dns/queries").json["items"], [])
        self.assertEqual(self.post("/simulation/reset", {}, csrf).status_code, 200)
        self.assertEqual(self.client.get(ROOT + "/dns/queries").json["items"], [])

    def test_api_contract_and_unavailable_routes(self):
        csrf = self.start()
        status = self.client.get(ROOT + "/system/status").json
        self.assertEqual(set(status), {"mode", "version", "hostname", "uptime_s", "heap_free_bytes",
                                     "heap_min_bytes", "psram_total_bytes", "psram_free_bytes",
                                     "flash_total_bytes", "flash_app_bytes", "reset_reason",
                                     "wifi", "modules"})
        self.assertEqual(set(status["wifi"]), {"state", "ssid", "ip", "rssi_dbm", "phase", "ap_active",
                                              "pending", "rolled_back", "disconnect_reason", "power_save"})
        self.assertIsNone(status["wifi"]["power_save"])
        cfg = self.client.get(ROOT + "/config").json
        self.assertNotIn("wifi_password", cfg)
        self.assertEqual(self.post("/config", {"wifi_ssid": "Lab", "wifi_password": "ExamplePassword"}, csrf).status_code, 200)
        self.assertNotIn("ExamplePassword", self.path.read_text())
        self.assertEqual(self.post("/wol/send", {}, csrf).status_code, 501)
        self.assertEqual(self.post("/simulation/scenario", {"scenario": "invalid"}, csrf).status_code, 400)
        with self.client.get("/") as page:
            self.assertEqual(page.status_code, 200)
        self.assertEqual(self.client.get(ROOT + "/absent").status_code, 404)

    def test_scan_contract_and_dns_rebinding_guard(self):
        csrf = self.start()
        self.assertEqual(self.client.get(ROOT + "/wifi/scan").json, {"items": [], "in_progress": False})
        self.assertEqual(self.post("/wifi/scan", {}).status_code, 403)
        scan = self.post("/wifi/scan", {}, csrf)
        self.assertEqual(scan.status_code, 200)
        self.assertEqual(set(scan.json["items"][0]), {"ssid", "bssid", "rssi_dbm", "channel", "security"})
        self.assertEqual(self.post("/wifi/scan", {}, csrf).status_code, 429)
        self.assertEqual(self.client.get("/", headers={"Host": "unsafe.example"}).status_code, 400)

    def test_v02_pause_atomic_import_and_client_contract(self):
        csrf = self.start()
        hdr = {"X-CSRF-Token": csrf, "Content-Type": "text/plain"}
        url = ROOT + "/dns/blocklist/update"
        query = {"domain": "video.ads.test", "client_ip": "192.168.1.101"}
        self.assertEqual(self.client.post(url, data="*.ads.test\n", headers=hdr).status_code, 200)
        failed = self.client.post(url, data="bad..test\n", headers=hdr)
        self.assertEqual(failed.status_code, 400)
        self.assertEqual(self.post("/simulation/query", query, csrf).json["result"], "blocked")
        self.assertEqual(self.post("/dns/pause", {"seconds": 60}, csrf).status_code, 200)
        self.assertEqual(self.post("/simulation/query", query, csrf).json["result"], "allowed")
        stats = self.client.get(ROOT + "/dns/stats").json
        self.assertGreater(stats["paused_s"], 0)
        self.assertEqual(len(stats["history_allowed"]), 24)
        self.assertGreater(stats["history_blocked"][-1], 0)
        self.assertEqual(stats["clients"], [{"ip": query["client_ip"], "total": 2, "blocked": 1}])
        items = self.client.get(ROOT + "/dns/queries").json["items"]
        self.assertEqual(items[0]["client_ip"], query["client_ip"])
        self.assertEqual(self.post("/dns/pause", {"seconds": 0}, csrf).status_code, 200)
        self.assertEqual(self.post("/simulation/query", query, csrf).json["result"], "blocked")
        self.assertEqual(self.post("/config", {"dns_logging": False}, csrf).status_code, 200)
        self.assertEqual(self.client.get(ROOT + "/dns/stats").json["clients"], [])
        self.assertTrue(self.client.post(url, data="a" * 8193, headers=hdr).status_code == 413)

    def test_rejects_ill_formed_unicode_input(self):
        self.assertEqual(self.post("/auth/setup", {"password": "password for test\ud800"}).status_code, 400)
        csrf = self.start()
        self.assertEqual(self.post("/config", {"wifi_ssid": "lab\ud800", "wifi_password": ""}, csrf).status_code, 400)
        self.assertEqual(self.post("/config", {"wifi_ssid": "new"}, csrf).status_code, 400)

    def test_auth_failures_are_rate_limited(self):
        self.start()
        for _ in range(5):
            self.assertEqual(self.post("/auth/login", {"password": "not the password"}).status_code, 401)
        self.assertEqual(self.post("/auth/login", {"password": PASSWORD}).status_code, 429)

    def test_expired_session_and_cross_origin_mutation(self):
        from unittest.mock import patch
        csrf = self.start()
        forbidden = self.client.post(ROOT + "/config", json={"hostname": "cross-site"},
                                     headers={"X-CSRF-Token": csrf, "Origin": "http://elsewhere.test"})
        self.assertEqual(forbidden.status_code, 403)
        with patch("simulator.security.time.monotonic", return_value=10**10):
            self.assertEqual(self.client.get(ROOT + "/system/status").status_code, 401)

    def test_invalid_payloads_and_factory_reset(self):
        csrf = self.start()
        self.assertEqual(self.post("/config", {"dns_logging": 1}, csrf).status_code, 400)
        self.assertEqual(self.post("/dns/blacklist", {"domain": "bad..test"}, csrf).status_code, 400)
        self.assertEqual(self.post("/system/reset", {"confirm": False}, csrf).status_code, 400)
        self.assertEqual(self.post("/system/reset", {"confirm": True}, csrf).status_code, 200)
        self.assertTrue(self.client.get(ROOT + "/auth/session").json["setup_required"])


if __name__ == "__main__":
    unittest.main()

