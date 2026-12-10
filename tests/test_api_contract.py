"""Compare live Flask payloads to the firmware's declared serialization schema."""
import re
import tempfile
import unittest
from pathlib import Path

from simulator.app import create_app

ROOT = Path(__file__).resolve().parents[1]
WEB = "components/web_server/web_server.c"
DNS = "components/dns_service/dns_service.c"
WIFI = "components/wifi_manager/wifi_manager.c"
SYSTEM = "components/system_manager/system_manager.c"
POLICY = "components/dns_service/dns_policy.c"


def function(path, name):
    source = (ROOT / path).read_text(encoding="utf-8")
    body = re.search(r"\b" + name + r"\([^;\n]*\)\s*\{(.*?)^\}", source, re.M | re.S)
    if not body:
        raise AssertionError(f"Could not find {name} in {path}")
    return body[1]


def fields(body, obj):
    return set(re.findall(r'\b(?:cJSON_Add\w+ToObject|ip_json|nullable)\(' + obj + r', "([\w]+)"', body))


class ContractTest(unittest.TestCase):
    def setUp(self):
        run = tempfile.TemporaryDirectory()
        self.addCleanup(run.cleanup)
        self.client = create_app(Path(run.name) / "state.json").test_client()
        setup = self.client.post("/api/v1/auth/setup", json={"password": "Contract-test-only"})
        self.assertEqual(setup.status_code, 200)
        self.csrf = {"X-CSRF-Token": setup.json["csrf"]}

    def get(self, route):
        response = self.client.get("/api/v1/" + route)
        self.assertEqual(response.status_code, 200)
        return response.json

    def test_shared_system_schema(self):
        status = self.get("system/status")
        expected = fields(function(WEB, "system_status"), "root") | fields(function(SYSTEM, "system_add_metrics"), "root")
        expected.add("wifi")
        self.assertEqual(set(status), expected)
        self.assertEqual(set(status["wifi"]), fields(function(WIFI, "wifi_status"), "root"))
        self.assertEqual(set(self.get("auth/session")), fields(function(WEB, "auth_info"), "value"))
        self.assertEqual(set(self.get("config")), fields(function(WEB, "public_config"), "root"))

    def test_shared_dns_schema(self):
        self.client.post("/api/v1/simulation/query", json={"domain": "ads.example.test"}, headers=self.csrf)
        stat = function(DNS, "dns_service_stats")
        data = self.get("dns/stats")
        self.assertEqual(set(data), fields(stat, "root"))
        self.assertEqual(set(data["clients"][0]), {"ip", "total", "blocked"})
        self.assertEqual(set(self.get("dns/queries")["items"][0]), fields(function(DNS, "dns_service_queries"), "row"))
        rules = fields(function(POLICY, "dns_service_rules"), "root") | {"built_in", "allow", "deny"}
        self.assertEqual(set(self.get("dns/blocklist")), rules)
        firmware = (ROOT / WEB).read_text(encoding="utf-8")
        for name in ("stats", "queries", "blocklist", "blocklist/update", "pause", "cache/clear", "whitelist", "blacklist"):
            self.assertIn('"dns/' + name + '"', firmware)


if __name__ == "__main__":
    unittest.main()

