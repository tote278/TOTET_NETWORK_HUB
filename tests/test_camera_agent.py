import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import Mock, patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from camera_agent import Agent, AgentConnection
sys.path.pop(0)


class CameraAgentTest(unittest.TestCase):
    def test_bridge_does_not_login_to_admin_route(self):
        connection = AgentConnection("192.168.1.101","192.168.1.107")
        http = Mock()
        response = http.getresponse.return_value
        response.read.return_value = json.dumps({"token":"a"*64}).encode()
        response.status = 200
        with patch("http.client.HTTPConnection",return_value=http):
            connection.request("auth/login",{"password":"fixture"})
            connection.command("lan_start",fps=2)
        first, second = http.request.call_args_list
        self.assertEqual(first.args[1],"/api/v1/bridge/login")
        self.assertEqual(second.args[1],"/api/v1/bridge/vision")
        self.assertEqual(second.args[3]["Authorization"],"Bearer "+"a"*64)
        self.assertNotIn("Cookie",second.args[3])

    def test_camera_stays_closed_when_dashboard_intent_is_off(self):
        with tempfile.TemporaryDirectory() as path:
            agent = Agent(Path(path),Path(path),"")
            agent.password = "fixture"
            agent.prefs["ip"] = "192.168.1.101"
            agent.discover = Mock(return_value=("192.168.1.101","192.168.1.107"))
            agent.ensure_camera = Mock()
            agent.master = Mock(ip="192.168.1.101",local="192.168.1.107",cookie="fixture")
            agent.master.request.return_value = {"wanted":False,"revision":3}
            agent.advance()
            agent.ensure_camera.assert_not_called()
            agent.master.request.assert_called_once_with("bridge/sync",{"phase":"ready"})
