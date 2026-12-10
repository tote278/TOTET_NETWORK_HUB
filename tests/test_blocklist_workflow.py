import hashlib
import io
import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import MagicMock, patch

from scripts import blocklist_workflow as workflow
from scripts.build_blocklist import decode, parse


class BlocklistWorkflowTests(unittest.TestCase):
    def test_balanced_combines_pinned_feeds_and_local_rules(self):
        path = Path(__file__).resolve().parents[1] / "docs/blocklist-research-sources.json"
        registry = json.loads(path.read_text(encoding="utf-8"))
        sources, local, consensus = workflow.select_preset(registry, "balanced")
        self.assertEqual([source["name"] for source in sources], ["OISD Small", "AdGuard DNS Filter", "ABPVN AdGuard"])
        self.assertTrue(consensus)
        self.assertEqual(local.name, "comic-staged.txt")
        selected, _, _ = workflow.compile_rules([b"ads-one.example\nshared.example\n", b"shared.example\n"],
                                                "base", (), prefer_consensus=True, local=b"local.example\n")
        self.assertEqual(list(selected), ["local.example", "shared.example", "ads-one.example"])

    def test_tls_source_url_excludes_credentials_and_plain_http(self):
        for url in ("http://example.com/list", "https://u:p@example.com/list", "https://example.com/list#abc"):
            with self.subTest(url=url), self.assertRaises(ValueError):
                workflow.source_url(url)

    def test_download_body_checks_hash_encoding_and_size(self):
        digest = hashlib.sha256(b"example.com").hexdigest()
        self.assertEqual(workflow.read_source(io.BytesIO(b"example.com"), digest, 12), b"example.com")
        with self.assertRaisesRegex(ValueError, "SHA"):
            workflow.read_source(io.BytesIO(b"example.net"), digest, 12)
        with self.assertRaisesRegex(ValueError, "size"):
            workflow.read_source(io.BytesIO(b"example.com"), digest, 10)

    def test_multiple_formats_and_explicit_allowlist(self):
        feeds = [
            b"0.0.0.0 telemetry.example.com ad.example.com\nexample.org\n*.track.example.org\n127.0.0.2\n",
            b"||ad.example.com^\n@@||login.example.com^\n||bad.example.com^$third-party\n",
        ]
        selected, blob, stats = workflow.compile_rules(feeds, "psram", {"telemetry.example.com"})
        self.assertEqual(list(selected)[0], "ad.example.com")
        self.assertEqual(decode(blob), {
            "ad.example.com": 3, "example.org": 1, "track.example.org": 2
        })
        self.assertEqual(stats["allow_exclusions"], 1)
        self.assertGreater(stats["rejected"], 0)

    def test_local_targets_require_a_literal_lan_address(self):
        for host in ("localhost", "8.8.8.8", "127.0.0.1", "10.0.0.5:8080"):
            with self.subTest(host=host), self.assertRaises(ValueError):
                workflow.lan_ip(host)
        self.assertEqual(str(workflow.lan_ip("192.168.4.1")), "192.168.4.1")

    def test_browser_rules_do_not_turn_into_dns_blocks(self):
        raw = (
            "news.example##.ad\nreader.example#@#.ad\napp.example#$#body {}\nspaced.example ##.ad\n"
            "||cdn.example/ad.js$script\n||scope.example^$domain=news.example\n"
            "||partner.example^$third-party\n||image.example^$image\n"
            "0.0.0.0 ads.example # ordinary comment\n"
            "||quảngcáo.example^\n@@||safe.example^\n"
        ).encode("utf-8")
        selected, _, stats = workflow.compile_rules([raw], "base", set())
        self.assertEqual(selected, {"ads.example": 1, "quảngcáo.example".encode("idna").decode(): 2})
        self.assertEqual(stats["classes"], {
            "cosmetic": 4, "url": 1, "domain_scoped": 1, "third_party": 1,
            "resource_type": 1, "exact": 1, "suffix": 1, "exception": 1,
        })
        self.assertEqual(parse("news.example##.ad\nspaced.example ##.ad\n0.0.0.0 ads.example # comment\n")[0],
                         {"ads.example": 2})

    def test_unconditional_badfilter_disables_the_matching_rule(self):
        feeds = [b"||cancelled.example^\n||scoped.example^\n",
                 b"||cancelled.example^$badfilter\n||scoped.example^$image,badfilter\n"]
        selected, _, stats = workflow.compile_rules(feeds, "base", ())
        self.assertEqual(selected, {"scoped.example": 2})
        self.assertEqual(stats["classes"]["badfilter"], 1)

    def test_protected_reader_hosts_cannot_be_emitted(self):
        raw = b"||truyenqqko.com^\nst.truyenqqko.com\n||hinhhinh.com^\nexample.org\n"
        selected, _, stats = workflow.compile_rules([raw], "base", ())
        self.assertEqual(selected, {"example.org": 1})
        self.assertEqual(stats["allow_exclusions"], 3)

    def test_protected_child_disables_ancestor_suffix_only(self):
        feeds = [b"example.com\n*.example.com\n*.ads.example.com\n"]
        selected, _, stats = workflow.compile_rules(feeds, "base", {"login.example.com"})
        self.assertEqual(selected, {"example.com": 1, "ads.example.com": 2})
        self.assertEqual(stats["allow_exclusions"], 1)

    def test_supported_feed_exception_protects_its_descendants(self):
        feeds = [b"||example.com^\n@@||login.example.com^\ncdn.login.example.com\ncdn.ads.example.com\n"]
        selected, _, stats = workflow.compile_rules(feeds, "base", set())
        self.assertEqual(selected, {"cdn.ads.example.com": 1})
        self.assertEqual(stats["allow_exclusions"], 2)

    def test_upload_requires_authenticated_live_session_and_checks_state(self):
        from scripts.build_blocklist import encode

        raw = encode({"ads.example.com": 1})
        with tempfile.TemporaryDirectory() as folder:
            artifact = Path(folder) / "fixture.tci"
            artifact.write_bytes(raw)
            artifact.with_suffix(".tci.json").write_text(json.dumps({
                "sha256": hashlib.sha256(raw).hexdigest(), "domains": 1,
            }), encoding="utf-8")
            api = MagicMock()
            api.url = "http://192.168.4.1/api/v1/"
            api.json.side_effect = [{"mode": "firmware"}, {"authenticated": True, "csrf": "fixture"},
                                    {"compact_bytes_limit": 32768}, {"compact_active": True, "imported_count": 1}]
            api.opener.open.return_value.__enter__.return_value.status = 200
            with patch.object(workflow, "Api", return_value=api), patch.object(workflow, "prompt_password"), patch("builtins.print"):
                workflow.upload("192.168.4.1", artifact)
                request = api.opener.open.call_args.args[0]
                self.assertEqual(request.get_header("X-csrf-token"), "fixture")
                self.assertEqual(request.data, raw)
                api.json.side_effect = [{"mode": "simulation"}]
                with self.assertRaisesRegex(ValueError, "firmware"):
                    workflow.upload("192.168.4.1", artifact)
                self.assertEqual(api.opener.open.call_count, 1)


if __name__ == "__main__":
    unittest.main()

