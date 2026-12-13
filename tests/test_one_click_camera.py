import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import one_click_camera as bridge
sys.path.pop(0)


class OneClickCameraTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.path = Path(directory.name)
        self.camera = bridge.Camera(self.path, self.path, "")
        self.camera.password = "fixture"

    def test_fresh_start_has_no_camera_and_stop_survives_restart(self):
        with patch.object(self.camera, "discover") as discover:
            self.camera.reconcile()
            discover.assert_not_called()
        self.assertFalse(self.camera.running)
        self.camera.action({"action":"start"})
        self.assertTrue(bridge.Camera(self.path, self.path, "").running)
        self.camera.action({"action":"stop"})
        self.assertFalse(bridge.Camera(self.path, self.path, "").running)
        self.assertNotIn("fixture", self.camera.prefs_path.read_text())

    def test_retry_rejects_mdns_address_with_wrong_mac(self):
        self.camera.prefs["master_mac"] = "02:00:00:00:00:01"
        with patch.object(bridge, "addresses", return_value=["192.168.1.2","192.168.1.3"]), \
             patch.object(bridge, "verified_route", side_effect=[OSError(),("192.168.1.3","192.168.1.4")]) as check:
            self.assertEqual(self.camera.discover(), ("192.168.1.3","192.168.1.4"))
            self.assertEqual(check.call_count, 2)

    def test_model_upload_waits_for_explicit_ai_start(self):
        self.camera.master = Mock()
        self.camera.model_data = Mock(return_value=b"x"*8193)
        self.camera.action({"action":"model","model":5})
        status = dict(ram_model=0, selected=0, loaded=0, busy=0)
        self.camera.apply_model(status)
        self.camera.master.command.assert_called_once_with("upload",type=5)
        self.assertEqual([len(call.args[1]) for call in self.camera.master.request.call_args_list], [8192,1])
        self.camera.action({"action":"start"})
        self.camera.action({"action":"ai","model":5})
        self.camera.apply_model({**status,"ram_model":5})
        self.assertEqual(self.camera.master.command.call_args.args,("ai",))
