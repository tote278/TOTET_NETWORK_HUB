import tempfile
import unittest
from pathlib import Path

from scripts.build_blocklist import encode
from simulator.app import create_app


class V021Contract(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.client = create_app(Path(directory.name) / "state.json").test_client()
        session = self.client.post("/api/v1/auth/setup", json={"password": "Temporary-test-secret"})
        self.assertEqual(session.status_code, 200)
        self.headers = {"X-CSRF-Token": session.json["csrf"]}
        self.binary = self.headers | {"Content-Type": "application/octet-stream"}

    def test_corrupt_compact_and_rollback_preserve_rules(self):
        update = "/api/v1/dns/blocklist/compact"
        fixture = encode({"new.test": 2})
        self.assertEqual(self.client.post(update, data=fixture).status_code, 403)
        success = self.client.post(update, data=fixture, headers=self.binary)
        self.assertTrue(success.json["compact_active"])
        self.assertEqual(success.json["imported_count"], 1)
        corrupt = fixture[:-1] + bytes([fixture[-1] ^ 1])
        self.assertEqual(self.client.post(update, data=corrupt, headers=self.binary).status_code, 400)
        after = self.client.get("/api/v1/dns/blocklist").json
        self.assertEqual(after["built_in"], [{"domain": "new.test", "mode": "suffix"}])
        self.assertEqual(self.client.post("/api/v1/simulation/query", json={"domain": "x.new.test"},
                                         headers=self.headers).json["result"], "blocked")
        fallback = self.client.post("/api/v1/dns/blocklist/rollback", json={}, headers=self.headers)
        self.assertFalse(fallback.json["compact_active"])
        self.assertEqual(fallback.json["imported_count"], 3)
        self.assertEqual(self.client.post(update, data=b"x" * 32769, headers=self.binary).status_code, 413)

    def test_upstream_mode_validation_and_explicit_dhcp_restore(self):
        route = "/api/v1/dns/upstreams"
        setup = {"source": "manual", "primary": "192.168.1.26", "secondary": None}
        self.assertEqual(self.client.post(route, json=setup, headers=self.headers).status_code, 400)
        self.assertEqual(self.client.post(route, json=setup | {"primary": "127.0.0.1"},
                                          headers=self.headers).status_code, 400)
        setup |= {"primary": "192.168.1.2", "secondary": "192.168.1.3"}
        self.assertEqual(self.client.post(route, json=setup, headers=self.headers).json["source"], "manual")
        live = self.client.get(route).json
        self.assertEqual(live["effective_primary"], "192.168.1.2")
        self.assertEqual(live["effective_secondary"], "192.168.1.3")
        self.assertEqual(self.client.post(route, json={"source": "dhcp"}, headers=self.headers).json["source"], "dhcp")


if __name__ == "__main__":
    unittest.main()

