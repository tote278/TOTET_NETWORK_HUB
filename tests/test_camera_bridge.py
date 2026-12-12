import hashlib
import io
import http.client
import secrets
import threading
import time
import unittest
from types import SimpleNamespace
from unittest.mock import patch

from tools import camera_bridge as camera


class CameraBridgeTest(unittest.TestCase):
    def setUp(self):
        self.key = secrets.token_hex(16)
        self.image = b"opaque-camera-packet"
        self.capture = SimpleNamespace(latest=(17, time.monotonic(), self.image))
        # Test server transport on loopback without opening a LAN listener.
        with patch.object(camera, "lan_ip", lambda address: address):
            self.server = camera.Bridge("127.0.0.1", "127.0.0.1", self.capture, self.key, port=0)
        self.thread = threading.Thread(target=self.server.serve_forever, kwargs={"poll_interval":0.01})
        self.thread.start()

    def tearDown(self):
        self.server.shutdown()
        self.server.server_close()
        self.thread.join()

    def pull(self, req, key=None):
        conn = http.client.HTTPConnection(*self.server.server_address, timeout=1)
        try:
            conn.request("GET", "/frame.jpg", headers={"X-Totet-Request":req,
                         "X-Totet-Mac":camera.tag(key or self.key, req)})
            response = conn.getresponse()
            return response.status, dict(response.getheaders()), response.read()
        finally:
            conn.close()

    def signed_request(self, previous=0, offset=0):
        return f"{int(time.time())+offset}.{secrets.token_hex(16)}.{previous}"

    def test_auth_integrity_and_replay(self):
        req = self.signed_request()
        status, headers, data = self.pull(req)
        self.assertEqual((status, data), (200, self.image))
        expected = camera.tag(self.key, f"{req.split('.')[1]}.17.{hashlib.sha256(data).hexdigest()}")
        self.assertEqual(headers["X-Totet-Mac"], expected)
        self.assertEqual(self.pull(req)[0], 403)
        self.assertEqual(self.pull(self.signed_request(), "wrong")[0], 403)
        self.assertEqual(self.pull(self.signed_request(offset=-120))[0], 403)

    def test_no_duplicate_or_stale_frames(self):
        self.assertEqual(self.pull(self.signed_request(previous=17))[0], 204)
        self.capture.latest = (18, time.monotonic()-2, self.image)
        self.assertEqual(self.pull(self.signed_request())[0], 503)
        self.capture.latest = None
        self.assertEqual(self.pull(self.signed_request())[0], 503)

    def test_zero_length_startup_and_bounded_capture(self):
        def packet(data):
            header = f"--ffmpeg\r\nContent-length: {len(data)}\r\n\r\n"
            return header.encode() + data + b"\r\n"

        jpeg = bytes.fromhex("ffd81234ffd9")
        capture = camera.Capture.__new__(camera.Capture)
        capture.count = capture.oversize = 0
        capture.latest = None
        packets = packet(b"") + packet(b"x" * (camera.LIMIT + 1)) + packet(jpeg)
        capture.process = SimpleNamespace(stdout=io.BytesIO(packets))
        capture._read()
        self.assertEqual((capture.count, capture.oversize), (1, 1))
        self.assertIsNone(capture.latest)

    def test_interface_and_camera_filter(self):
        for addr in ["0.0.0.0", "127.0.0.1", "1.1.1.1", "224.0.0.1", "::"]:
            with self.assertRaises(ValueError):
                camera.lan_ip(addr)
        self.assertFalse(camera.TARGET.match("@device_pnp_x#vid_04f2&pid_b76f&mi_00"))
        self.assertFalse(camera.TARGET.match("@device_pnp_x#vid_4c4a&pid_4a551&mi_00"))
        self.assertTrue(camera.TARGET.match("@device_pnp_x#vid_4c4a&pid_4a55&mi_00"))
