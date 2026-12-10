import unittest

from scripts.dns_latency_bench import describe, quantile


class DnsLatencySummaryTests(unittest.TestCase):
    def test_nearest_rank_does_not_interpolate(self):
        self.assertEqual(quantile([1.0, 2.0, 9.0, 20.0], 50), 2.0)
        self.assertEqual(quantile([1.0, 2.0, 9.0, 20.0], 99), 20.0)
        self.assertIsNone(quantile([], 95))

    def test_timeouts_and_wrong_answers_cannot_pass(self):
        small = [{'latency_ms': 4.0, 'result': 'ok'}] * 499
        self.assertTrue(describe(small + [{'latency_ms': 4.5, 'result': 'ok'}], 500)['meets_target'])
        for failure in ('timeout', 'unexpected'):
            report = describe(small + [{'result': failure}], 500)
            self.assertEqual(report['successful'], 499)
            self.assertFalse(report['meets_target'])
        self.assertFalse(describe(small, 500)['meets_target'])
