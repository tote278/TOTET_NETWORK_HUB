import struct
import unittest

from scripts.hardware_smoke import Api, answer_summary, dns_query, latency_summary


class HardwareProbeTests(unittest.TestCase):
    def test_default_http_port_is_omitted_for_v021_hub(self):
        self.assertEqual(Api("192.168.1.109", 0).url, "http://192.168.1.109/api/v1/")
        self.assertEqual(Api("127.0.0.1", 0, port=8765).url, "http://127.0.0.1:8765/api/v1/")

    def test_a_and_aaaa_records_and_ttl(self):
        for record_type, wire_size in ((1, 4), (28, 16)):
            with self.subTest(record_type=record_type):
                ident, query = dns_query("example.com", record_type)
                self.assertEqual(struct.unpack(">HH", query[-4:]), (record_type, 1))
                reply = (
                    struct.pack(">6H", ident, 0x8180, 1, 1, 0, 0) + query[12:]
                    + b"\xc0\x0c" + struct.pack(">HHIH", record_type, 1, 300, wire_size)
                    + bytes(wire_size)
                )
                self.assertEqual(answer_summary(reply, record_type), (1, 300))
                with self.assertRaisesRegex(ValueError, "truncated"):
                    answer_summary(reply[:-1], record_type)

    def test_latency_percentiles_use_observed_values(self):
        samples = [{"latency_ms": ms} for ms in (3, 1, 2, 4)]
        self.assertEqual(latency_summary(samples), {"samples": 4, "p50": 2, "p95": 4, "p99": 4})

