"""TOTET Windows camera bridge. Forward native MJPEG packets from the Jieli only."""
import hashlib
import hmac
import ipaddress
import os
import re
import secrets
import shutil
import socket
import subprocess
import threading
import time
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

PORT = 8765
LIMIT = 65536
TARGET = re.compile(r"^@device_pnp_.*#vid_4c4a&pid_4a55(?:&|#)", re.I)
PRIVATE = tuple(map(ipaddress.ip_network, ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16")))


def lan_ip(text):
    ip = ipaddress.IPv4Address(text)
    if not any(ip in network for network in PRIVATE):
        raise ValueError("Chọn địa chỉ IPv4 LAN riêng.")
    return str(ip)


def executable():
    candidates = [shutil.which("ffmpeg"),
                  Path(os.environ.get("ProgramFiles", "")) / "BlueStacks_nxt/ffmpeg.exe",
                  Path(os.environ.get("ProgramFiles(x86)", "")) / "Labcenter Electronics/Proteus 8 Professional/BIN/ffmpeg.exe"]
    for path in candidates:
        if path and Path(path).is_file():
            return str(path)
    raise RuntimeError("Không tìm thấy FFmpeg có DirectShow.")


def devices(exe):
    result = subprocess.run([exe, "-hide_banner", "-list_devices", "true", "-f", "dshow", "-i", "dummy"],
                            capture_output=True, timeout=8, creationflags=subprocess.CREATE_NO_WINDOW)
    names = re.findall(r'Alternative name\s+"([^"]+)"', result.stderr.decode(errors="replace"))
    return [name for name in names if TARGET.match(name)]


def tag(key, message):
    return hmac.new(key.encode("ascii"), message.encode("ascii"), hashlib.sha256).hexdigest()


class Capture:
    def __init__(self, exe, device):
        if not TARGET.match(device) or device not in devices(exe):
            raise ValueError("Chưa thấy webcam 4C4A:4A55.")
        cmd = [exe, "-hide_banner", "-loglevel", "error", "-nostdin", "-f", "dshow",
               "-video_size", "352x288", "-framerate", "25", "-vcodec", "mjpeg",
               "-i", "video=" + device, "-map", "0:v:0", "-an", "-c:v", "copy",
               "-f", "mpjpeg", "-flush_packets", "1", "pipe:1"]
        self.process = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                        creationflags=subprocess.CREATE_NO_WINDOW)
        self.latest = None
        self.count = 0
        self.oversize = 0
        self.error = ""
        self.started = time.monotonic()
        self.worker = threading.Thread(target=self._read, daemon=True)
        self.worker.start()

    def _read(self):
        pipe = self.process.stdout
        seq = secrets.randbelow(2**31)+1
        try:
            while True:
                boundary = pipe.readline(128)
                if not boundary:
                    raise EOFError
                if not boundary.strip():
                    continue
                if not boundary.startswith(b"--"):
                    raise ValueError
                length = None
                for _ in range(8):
                    line = pipe.readline(256)
                    if line == b"\r\n":
                        break
                    if line.lower().startswith(b"content-length:"):
                        length = int(line.split(b":", 1)[1])
                if length == 0:  # DirectShow can emit an empty packet on stream startup.
                    continue
                if length is None or not 0 < length <= 2**20:
                    raise ValueError
                if length > LIMIT:
                    remaining = length
                    while remaining:
                        part = pipe.read(min(remaining, 8192))
                        if not part:
                            raise EOFError
                        remaining -= len(part)
                    self.oversize += 1
                    continue
                data = pipe.read(length)
                if len(data) != length:
                    raise EOFError
                if data.startswith(b"\xff\xd8") and data.endswith(b"\xff\xd9"):
                    seq = seq % 0xffffffff + 1
                    self.latest = (seq, time.monotonic(), data)
                    self.count += 1
        except (ValueError, EOFError, OSError):
            self.error = "Mất webcam hoặc không nhận được MJPEG 352×288."
        finally:
            self.latest = None

    def close(self):
        if self.process.poll() is None:
            self.process.terminate()
        self.process.wait(timeout=4)
        self.worker.join(timeout=2)
        self.process.stdout.close()


class Bridge(HTTPServer):
    allow_reuse_address = False

    def __init__(self, bind, master, capture, key, port=PORT):
        self.master = lan_ip(master)
        self.capture = capture
        self.key = key
        self.seen = {}
        self.sent = 0
        self.last_sent = 0
        super().__init__((lan_ip(bind), port), FrameHandler)

    def verify_request(self, sock, addr):
        sock.settimeout(1)
        return addr[0] == self.master

    def handle_error(self, request, client_address):
        pass  # A disconnected client must not interrupt capture or expose headers.


class FrameHandler(BaseHTTPRequestHandler):
    # Buffer headers and JPEG together. BaseHTTPRequestHandler flushes after each request.
    wbufsize = LIMIT + 1024
    disable_nagle_algorithm = True

    def log_message(self, *args):
        pass

    def empty(self, code):
        self.send_response(code)
        self.send_header("Content-Length", "0")
        self.end_headers()

    def do_GET(self):
        server = self.server
        if self.path != "/frame.jpg":
            return self.empty(404)
        req = self.headers.get("X-Totet-Request", "")
        parts = re.fullmatch(r"(\d{10})\.([a-f0-9]{32})\.(\d{1,10})", req, re.ASCII)
        proof = self.headers.get("X-Totet-Mac", "")
        if not parts or not re.fullmatch("[a-f0-9]{64}", proof) or not hmac.compare_digest(tag(server.key, req), proof):
            return self.empty(403)
        stamp, nonce, previous = parts.groups()
        now = int(time.time())
        server.seen = {n: expiry for n, expiry in server.seen.items() if expiry >= now}
        if abs(now-int(stamp)) > 30 or nonce in server.seen or len(server.seen) >= 512:
            return self.empty(403)
        server.seen[nonce] = int(stamp)+30
        latest = server.capture.latest
        if not latest or time.monotonic()-latest[1] > 1:
            return self.empty(503)
        seq, _, data = latest
        if seq == int(previous):
            return self.empty(204)
        self.send_response(200)
        self.send_header("Content-Type", "image/jpeg")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Frame-Id", str(seq))
        digest = hashlib.sha256(data).hexdigest()
        self.send_header("X-Totet-Mac", tag(server.key, f"{nonce}.{seq}.{digest}"))
        self.end_headers()
        self.wfile.write(data)
        self.wfile.flush()
        server.sent += 1
        server.last_sent = time.monotonic()


def gui():
    import tkinter as tk
    from tkinter import ttk, messagebox
    root = tk.Tk()
    root.title("TOTET · Camera Bridge")
    panel = ttk.Frame(root, padding=16)
    panel.pack(fill="both", expand=True)
    panel.columnconfigure(1, weight=1)
    master = tk.StringVar()
    bind = tk.StringVar()
    key = tk.StringVar()
    device = tk.StringVar()
    status = tk.StringVar(value="Đã tắt")
    capture = server = None
    choices = []
    addresses = []
    for i, (label, var) in enumerate([("Webcam USB", device), ("IP MASTER được phép", master),
                                      ("IP Wi-Fi laptop", bind), ("Khóa phiên", key)]):
        ttk.Label(panel, text=label).grid(row=i, column=0, sticky="w", padx=4)
        if i == 0:
            select = ttk.Combobox(panel, textvariable=var, state="readonly", width=46)
            select.grid(row=i, column=1, sticky="ew")
        else:
            field = ttk.Entry(panel, textvariable=var, state="readonly" if i==3 else "normal",
                              show="•" if i==3 else "")
            field.grid(row=i, column=1, sticky="ew")
            if i != 3:
                addresses.append(field)

    def set_streaming(active):
        select.configure(state="disabled" if active else "readonly")
        for field in addresses:
            field.configure(state="readonly" if active else "normal")
        for action in (start, reload_devices):
            buttons[action].configure(state="disabled" if active else "normal")
        for action in (stop, copy_key):
            buttons[action].configure(state="normal" if active else "disabled")

    def refresh():
        nonlocal choices
        choices = devices(executable())
        select["values"] = [f"Jieli 4C4A:4A55 · {i+1}" for i in range(len(choices))]
        device.set("")
        if choices:
            select.current(0)
        try:
            with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as route:
                route.connect((lan_ip(master.get()), PORT))
                bind.set(lan_ip(route.getsockname()[0]))
        except OSError:
            pass
        status.set("Sẵn sàng" if choices else "Chưa thấy webcam Jieli")

    def stop():
        nonlocal server, capture
        if server:
            server.shutdown()
            server.server_close()
            server = None
        if capture:
            capture.close()
            capture = None
        set_streaming(False)
        key.set("")
        status.set("Đã tắt")

    def start():
        nonlocal capture, server
        if capture:
            return
        try:
            if select.current() < 0:
                raise ValueError("Chọn webcam Jieli.")
            lan_ip(bind.get())
            lan_ip(master.get())
            capture = Capture(executable(), choices[select.current()])
            set_streaming(True)
            key.set(secrets.token_hex(16))
            server = Bridge(bind.get(), master.get(), capture, key.get())
            threading.Thread(target=server.serve_forever, kwargs={"poll_interval":0.1}, daemon=True).start()
        except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as e:
            stop()
            messagebox.showerror("Camera Bridge", str(e))

    def stats():
        if server:
            elapsed = max(0.1, time.monotonic()-capture.started)
            age = time.monotonic()-server.last_sent
            status.set(capture.error or f"{capture.count/elapsed:.1f} FPS USB · đã gửi {server.sent} · "
                       + ("MASTER đang lấy ảnh" if age < 3 else "Đang chờ MASTER"))
        root.after(500, stats)

    def copy_key():
        if key.get():
            root.clipboard_clear()
            root.clipboard_append(key.get())

    def reload_devices():
        if not server:
            try:
                refresh()
            except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as e:
                status.set(str(e))
    controls = ttk.Frame(panel)
    controls.grid(row=4, columnspan=2, pady=8)
    buttons = {}
    for label, fn in [("Tìm webcam", reload_devices), ("Bật truyền", start), ("Chép khóa", copy_key), ("Dừng", stop)]:
        buttons[fn] = ttk.Button(controls, text=label, command=fn)
        buttons[fn].pack(side="left")
    set_streaming(False)
    ttk.Label(panel, textvariable=status).grid(row=5, columnspan=2, sticky="w")
    root.protocol("WM_DELETE_WINDOW", lambda: (stop(), root.destroy()))
    reload_devices()
    stats()
    root.mainloop()


if __name__ == "__main__":
    gui()
