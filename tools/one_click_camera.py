"""Local Camera Studio for the existing TOTET bridge2 firmware."""
import argparse
import ctypes
import hashlib
import http.client
from http.cookies import SimpleCookie
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
import os
import re
from pathlib import Path
import secrets
import socket
import struct
import subprocess
import sys
import threading
import time
import webbrowser

from camera_bridge import Bridge, Capture, devices, executable, lan_ip, LIMIT

NAME = "totet-hub.local"
ASSETS = Path(__file__).resolve().parent
MODELS = {1:"Motion", 2:"Color Lab", 3:"Face", 4:"Person", 5:"Cat", 6:"Dog",
          7:"Hand", 8:"Gesture", 9:"QR", 10:"Blob"}


def private_file(path, data):
    tmp = path.with_suffix(".tmp")
    tmp.write_bytes(data)
    tmp.replace(path)


def asset(name):
    path = ASSETS/name
    if path.is_file():
        return path
    relative = {"dashboard.css":"web/css/dashboard.css",
                "MODEL_CATALOG.json":"models/catalog/MODEL_CATALOG.json"}
    return ASSETS.parent/relative[name]


def addresses(hint):
    try:
        resolved = [row[4][0] for row in socket.getaddrinfo(NAME, 80, socket.AF_INET, socket.SOCK_STREAM)]
    except OSError:
        resolved = []
    return dict.fromkeys([*resolved, hint] if hint else resolved)


def verified_route(host, expected_mac):
    host = lan_ip(host)
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as route:
        route.connect((host, 80))
        local = lan_ip(route.getsockname()[0])
    address = lambda ip: struct.unpack("=I", socket.inet_aton(ip))[0]
    output = (ctypes.c_ubyte * 8)()
    length = ctypes.c_uint(8)
    code = ctypes.windll.iphlpapi.SendARP(address(host), address(local), ctypes.byref(output), ctypes.byref(length))
    if code or length.value != 6 or bytes(output[:6]).hex(":") != expected_mac:
        raise OSError("Không xác minh được MAC của MASTER.")
    return host, local


class MasterError(Exception):
    def __init__(self, status, code):
        super().__init__(code)
        self.status = status


class Master:
    def __init__(self, ip, local):
        self.ip, self.local = ip, local
        self.cookie = ""
        self.csrf = ""

    def request(self, route, payload=None, binary=False):
        conn = http.client.HTTPConnection(self.ip, timeout=18 if route == "auth/login" else 3,
                                          source_address=(self.local, 0))
        headers = {"Cookie":self.cookie, "X-CSRF-Token":self.csrf}
        if isinstance(payload, dict):
            payload = json.dumps(payload).encode()
            headers["Content-Type"] = "application/json"
        elif payload is not None:
            headers["Content-Type"] = "application/octet-stream"
        try:
            conn.request("GET" if payload is None else "POST", "/api/v1/"+route, payload, headers)
            response = conn.getresponse()
            data = response.read(LIMIT+1)
            if len(data) > LIMIT:
                raise OSError("Phản hồi MASTER vượt giới hạn.")
            if binary and response.status == 200:
                return data
            try:
                body = json.loads(data)
            except ValueError:
                body = {}
            if response.status != 200:
                raise MasterError(response.status, body.get("error", "MASTER HTTP "+str(response.status)))
            if route == "auth/login":
                self.cookie = "totet_sid=" + SimpleCookie(response.getheader("Set-Cookie",""))["totet_sid"].value
                self.csrf = body["csrf"]
            return body
        finally:
            conn.close()

    def login(self, password):
        public = self.request("auth/session")
        if public.get("mode") != "firmware" or public.get("setup_required"):
            raise OSError("MASTER chưa sẵn sàng để ghép nối.")
        self.request("auth/login", {"password":password})

    def command(self, command, **fields):
        return self.request("vision/control", dict(command=command, **fields))


class Camera:
    def __init__(self, directory, project, startup):
        self.directory, self.project, self.startup = directory, project, startup
        self.directory.mkdir(parents=True, exist_ok=True)
        self.prefs_path = directory/"settings.json"
        self.secret_path = directory/"pairing.dpapi"
        self.prefs = {"model":3, "fps":2, "resume_ai":False, "camera":False, "ip":None}
        if self.prefs_path.exists():
            self.prefs.update(json.loads(self.prefs_path.read_text(encoding="utf-8")))
        self.password = None
        self.master = self.capture = self.bridge = self.bridge_thread = None
        self.running = self.prefs["camera"]
        self.ai_requested = self.running and self.prefs["resume_ai"] and self.prefs.get("ai",False)
        self.stop_pending = False
        self.owned = self.running
        self.frame_cache = {"frame":None,"result":None}
        self.status = {}
        self.message = "Camera đã tắt"
        self.lock = threading.Lock()
        self.wake = threading.Event()
        self.closed = threading.Event()
        self.cancel_upload = threading.Event()
        self.next_login = 0

    def save(self):
        private_file(self.prefs_path, json.dumps(self.prefs).encode())

    def load_password(self):
        if not self.secret_path.exists():
            return
        import win32crypt
        _, data = win32crypt.CryptUnprotectData(self.secret_path.read_bytes(), None, None, None, 1)
        self.password = data.decode()

    def authenticate(self, password):
        ip, local = self.discover()
        master = Master(ip, local)
        master.login(password)
        if "source" not in master.request("vision/status"):
            raise OSError("Cần firmware Camera Bridge tương thích.")
        import win32crypt
        encrypted = win32crypt.CryptProtectData(password.encode(), "TOTET MASTER", None, None, None, 1)
        private_file(self.secret_path, encrypted)
        self.master, self.password = master, password
        self.prefs["ip"] = ip
        self.save()

    def discover(self):
        mac = os.environ.get("TOTET_MASTER_MAC", self.prefs.get("master_mac", "")).strip().lower()
        if not re.fullmatch(r"(?:[a-f0-9]{2}:){5}[a-f0-9]{2}", mac):
            raise OSError("Set TOTET_MASTER_MAC to the verified MASTER Wi-Fi STA MAC.")
        for host in addresses(self.prefs["ip"]):
            try:
                return verified_route(host, mac)
            except (OSError, ValueError):
                continue
        raise OSError("Đang chờ MASTER trên LAN.")

    def close_camera(self):
        if self.bridge:
            self.bridge.shutdown()
            self.bridge.server_close()
            self.bridge_thread.join()
            self.bridge = None
        if self.capture:
            self.capture.close()
            self.capture = None
        self.frame_cache = {"frame":None,"result":None}

    def ensure_camera(self, ip, local):
        if self.capture and self.capture.error:
            self.close_camera()
        if self.bridge and (self.bridge.master, self.bridge.server_address[0]) == (ip, local):
            return
        self.close_camera()
        exe = executable()
        found = devices(exe)
        if len(found) != 1:
            raise OSError("Đang chờ một webcam USB Jieli 4C4A:4A55.")
        self.capture = Capture(exe, found[0])
        try:
            self.bridge = Bridge(local, ip, self.capture, secrets.token_hex(16))
        except OSError:
            self.close_camera()
            raise OSError("Bridge không mở được cổng ảnh LAN.") from None
        self.bridge_thread = threading.Thread(target=self.bridge.serve_forever,
                                              kwargs={"poll_interval":0.1}, daemon=True)
        self.bridge_thread.start()

    def model_data(self, model):
        catalog = json.loads(asset("MODEL_CATALOG.json").read_text(encoding="utf-8"))
        row = next(x for x in catalog if x.get("adapter") == model)
        file = self.project/row["local"]
        if not file.is_file() or file.stat().st_size != row["bytes"]:
            raise OSError("Thiếu file model đúng phiên bản trong kho local.")
        data = file.read_bytes()
        if hashlib.sha256(data).hexdigest() != row["sha256"]:
            raise OSError("SHA-256 của model local không khớp.")
        return data

    def apply_model(self, status):
        model = self.prefs["model"]
        needs_upload = 4 <= model <= 8 and status["ram_model"] != model
        if status["selected"] and (needs_upload or status["selected"] != model):
            self.master.command("ai_stop")
            return
        if not status["loaded"] and not status["busy"] and needs_upload:
            data = self.model_data(model)
            self.message = "Đang nạp model vào PSRAM"
            # Restart interrupted uploads at byte zero.
            self.master.command("upload", type=model)
            for offset in range(0,len(data),8192):
                if self.cancel_upload.is_set():
                    self.master.command("unload")
                    return
                self.master.request("vision/chunk",data[offset:offset+8192])
        if self.ai_requested and not status["busy"] and status["selected"] != model:
            self.master.command("ai",type=model,score=50,nms=45,x=0,y=0,w=100,h=100,art=0)

    def reconcile(self):
        if not self.running:
            self.close_camera()
            if not self.stop_pending:
                self.status = {}
                self.message = "Camera đã tắt"
                return
        if not self.password:
            self.message = "Ghép nối MASTER để tiếp tục"
            return
        ip, local = self.discover()
        if self.prefs["ip"] != ip:
            self.prefs["ip"] = ip
            self.save()
        if not self.master or (self.master.ip,self.master.local) != (ip,local):
            self.master = Master(ip,local)
        if not self.master.cookie:
            if time.monotonic() < self.next_login:
                return
            self.next_login = time.monotonic()+15
            self.master.login(self.password)
        status = self.master.request("vision/status")
        self.status = status
        if not self.running:
            if status["source"] == "lan" and status["wanted"]:
                self.master.command("stop")
            self.stop_pending = False
            self.status = {}
            self.message = "Camera đã tắt"
            return
        if status["source"] == "usb" and status["wanted"]:
            self.close_camera()
            self.message = "MASTER đang dùng camera USB trực tiếp."
            return
        self.ensure_camera(ip,local)
        if not self.capture.latest:
            self.message = "Đang mở webcam"
            return
        if status["source"] != "lan" or (
            self.bridge.sent == 0 and time.monotonic()-self.capture.started > 3 and status["state"] in ("lan_auth","lan_offline")
        ):
            if status["wanted"]:
                self.master.command("stop")
                return
            self.master.command("lan_start",ip=local,key=self.bridge.key,fps=self.prefs["fps"])
            return
        self.message = "Camera đang chạy" if status["running"] else "Đang kết nối lại"
        if not status["running"]:
            self.frame_cache = {"frame":None,"result":None}
            if not self.prefs["resume_ai"]:
                self.ai_requested = False
            return
        if self.ai_requested or 4 <= self.prefs["model"] <= 8:
            self.apply_model(status)
        if not status["result_seq"]:
            self.frame_cache["result"] = None
        for kind, seq in (("frame",status["seq"]),("result",status["result_seq"])):
            if seq and (not self.frame_cache[kind] or self.frame_cache[kind][0] != seq):
                try:
                    data = self.master.request("vision/"+kind,binary=True)
                    self.frame_cache[kind] = (seq,data)
                except MasterError as e:
                    if e.status != 503:
                        raise

    def work(self):
        while not self.closed.is_set():
            with self.lock:
                try:
                    self.reconcile()
                except MasterError as e:
                    if e.status in (401,403) and self.master:
                        self.master.cookie = ""
                    self.message = str(e)
                except (OSError, ValueError, http.client.HTTPException, subprocess.SubprocessError) as e:
                    self.message = str(e) or "Đang kết nối lại"
                    self.frame_cache = {"frame":None,"result":None}
                    if not self.prefs["resume_ai"]:
                        self.ai_requested = False
            self.wake.wait(0.65)
            self.wake.clear()
        self.close_camera()

    def action(self, data):
        action = data.get("action")
        if action == "stop":
            self.cancel_upload.set()
        with self.lock:
            if action == "pair":
                password = data.get("password")
                if not isinstance(password,str) or not 1 <= len(password) <= 128:
                    raise ValueError("Nhập mật khẩu Dashboard.")
                self.authenticate(password)
            elif action == "start":
                if not self.password:
                    raise ValueError("Ghép nối MASTER trước khi bật camera.")
                self.cancel_upload.clear()
                self.running = self.owned = self.prefs["camera"] = True
            elif action == "stop":
                self.running = self.ai_requested = self.prefs["camera"] = self.prefs["ai"] = False
                self.stop_pending = self.owned
                self.owned = False
            elif action in ("model","ai"):
                model = data.get("model")
                if type(model) is not int or model not in MODELS:
                    raise ValueError("Chọn model hỗ trợ trên MASTER.")
                self.prefs["model"] = model
                if action == "ai":
                    if not self.running:
                        raise ValueError("Bật camera trước.")
                    self.ai_requested = self.prefs["ai"] = True
            elif action == "settings":
                fps = data.get("fps")
                if fps not in (2,3,4,5):
                    raise ValueError("FPS phải từ 2 đến 5.")
                import winreg
                with winreg.CreateKey(winreg.HKEY_CURRENT_USER,r"Software\Microsoft\Windows\CurrentVersion\Run") as key:
                    if data.get("startup"):
                        winreg.SetValueEx(key,"TOTET Camera Bridge",0,winreg.REG_SZ,self.startup)
                    else:
                        try:
                            winreg.DeleteValue(key,"TOTET Camera Bridge")
                        except FileNotFoundError:
                            pass
                self.prefs.update(resume_ai=bool(data.get("resume_ai")),fps=fps,startup=bool(data.get("startup")))
            else:
                raise ValueError("Lệnh không hợp lệ.")
            self.save()
        self.wake.set()


class Panel(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def setup(self):
        self.request.settimeout(25)
        super().setup()

    def send(self, status, data, mime="application/json"):
        if mime == "application/json":
            data = json.dumps(data).encode()
        self.send_response(status)
        self.send_header("Content-Length",str(len(data)))
        self.send_header("Content-Type",mime)
        self.send_header("Cache-Control","no-store")
        self.send_header("X-Content-Type-Options","nosniff")
        self.send_header("Referrer-Policy","no-referrer")
        self.send_header("Content-Security-Policy","default-src 'self'; frame-ancestors 'none'; "
                         "img-src 'self' blob:; style-src 'self'; base-uri 'none'; form-action 'none'")
        self.end_headers()
        try:
            self.wfile.write(data)
        except OSError:
            pass

    def valid(self):
        return self.headers.get("Host") == self.server.host

    def authorized(self):
        token = self.headers.get("X-TOTET-Panel","")
        return self.valid() and secrets.compare_digest(token.encode("utf-8"), self.server.token.encode())

    def do_GET(self):
        assets = {"/":("one_click_camera.html","text/html; charset=utf-8"),
                  "/panel.js":("one_click_camera.js","text/javascript; charset=utf-8"),
                  "/panel.css":("one_click_camera.css","text/css; charset=utf-8"),
                  "/dashboard.css":("dashboard.css","text/css; charset=utf-8")}
        if self.valid() and self.path in assets:
            name, mime = assets[self.path]
            return self.send(200,asset(name).read_bytes(),mime)
        if not self.authorized():
            return self.send(403,{"error":"Mở Camera Studio từ khay hệ thống."})
        camera = self.server.camera
        if self.path == "/status":
            status = camera.status
            self.send(200,{"paired":bool(camera.password),"wanted":camera.running,"ai":camera.ai_requested,
                "message":camera.message,"models":MODELS,
                "settings":{k:camera.prefs.get(k) for k in ("model","fps","resume_ai","startup","ip")},
                "stats":{k:status.get(k) for k in ("running","fps","selected","ai_runs","result_seq",
                                                  "run_us","internal","psram","ram_model")},
                "preview":{k:v[0] if v else 0 for k,v in camera.frame_cache.items()},
                "local":camera.bridge.server_address[0] if camera.bridge else None})
        elif self.path in ("/frame","/result"):
            cached = camera.frame_cache[self.path[1:]]
            if cached and camera.running:
                self.send(200,cached[1],"image/jpeg")
            else:
                self.send(404,{"error":"Chưa có ảnh."})
        else:
            self.send(404,{"error":"Không tìm thấy trang."})

    def do_POST(self):
        if (not self.authorized() or self.headers.get("Origin") != "http://"+self.server.host or
            self.headers.get_content_type() != "application/json"):
            return self.send(403,{"error":"Yêu cầu điều khiển không hợp lệ."})
        try:
            length = int(self.headers.get("Content-Length","0"))
            if self.path != "/control" or not 0 < length <= 2048:
                return self.send(400,{"error":"Yêu cầu điều khiển không hợp lệ."})
            data = json.loads(self.rfile.read(length))
            if not isinstance(data,dict):
                raise ValueError("Lệnh không hợp lệ.")
            self.server.camera.action(data)
        except (ValueError, OSError, MasterError, http.client.HTTPException) as e:
            return self.send(409,{"error":str(e)})
        self.send(200,{"ok":True})


def tray(url, camera):
    import win32api
    import win32con
    import win32gui
    notify = win32con.WM_USER+20
    open_studio = win32gui.RegisterWindowMessage("TOTET.CameraBridge.Open")
    def handle(window, msg, wparam, lparam):
        if msg == open_studio or (msg == notify and lparam == win32con.WM_LBUTTONUP):
            webbrowser.open(url)
        elif msg == notify and lparam == win32con.WM_RBUTTONUP:
            menu = win32gui.CreatePopupMenu()
            try:
                for command, name in ((1,"Camera Studio"),(2,"Dừng Camera"),(3,"Thoát")):
                    win32gui.AppendMenu(menu,win32con.MF_STRING,command,name)
                win32gui.SetForegroundWindow(window)
                x,y = win32gui.GetCursorPos()
                picked = win32gui.TrackPopupMenu(menu,win32con.TPM_RETURNCMD|win32con.TPM_RIGHTBUTTON,
                                                x,y,0,window,None)
                if picked == 1:
                    webbrowser.open(url)
                if picked in (2,3):
                    camera.action({"action":"stop"})
                if picked == 3:
                    win32gui.DestroyWindow(window)
            finally:
                win32gui.DestroyMenu(menu)
        elif msg == win32con.WM_ENDSESSION and wparam:
            win32gui.DestroyWindow(window)
        elif msg == win32con.WM_DESTROY:
            win32gui.Shell_NotifyIcon(win32gui.NIM_DELETE,(window,0))
            win32gui.PostQuitMessage(0)
        elif msg == taskbar:
            win32gui.Shell_NotifyIcon(win32gui.NIM_ADD,icon)
        return win32gui.DefWindowProc(window,msg,wparam,lparam)

    taskbar = win32gui.RegisterWindowMessage("TaskbarCreated")
    wc = win32gui.WNDCLASS()
    wc.hInstance = win32api.GetModuleHandle(None)
    wc.lpszClassName = "TOTETCameraBridgeTray"
    wc.lpfnWndProc = handle
    window = win32gui.CreateWindow(win32gui.RegisterClass(wc),"TOTET Camera Bridge",
                                    0,0,0,0,0,0,0,wc.hInstance,None)
    icon = (window,0,win32gui.NIF_ICON|win32gui.NIF_MESSAGE|win32gui.NIF_TIP,notify,
            win32gui.LoadIcon(0,win32con.IDI_APPLICATION),"TOTET Camera Bridge")
    win32gui.Shell_NotifyIcon(win32gui.NIM_ADD,icon)
    win32gui.PumpMessages()


def main():
    args = argparse.ArgumentParser()
    args.add_argument("--project",type=Path,default=ASSETS.parent)
    args.add_argument("--launcher",type=Path)
    args.add_argument("--tray",action="store_true")
    opts = args.parse_args()
    import win32api
    import win32event
    import win32gui
    mutex = win32event.CreateMutex(None,False,r"Local\TOTET.CameraBridge")
    if win32api.GetLastError() == 183:
        window = win32gui.FindWindow("TOTETCameraBridgeTray",None)
        if window and not opts.tray:
            win32gui.PostMessage(window,win32gui.RegisterWindowMessage("TOTET.CameraBridge.Open"),0,0)
        win32api.CloseHandle(mutex)
        return
    startup = f'"{opts.launcher}" --tray' if opts.launcher else subprocess.list2cmdline(
        [sys.executable,str(Path(__file__).resolve()),"--project",str(opts.project),"--tray"])
    camera = Camera(Path(os.environ["LOCALAPPDATA"])/"TOTET"/"Camera Bridge",opts.project,startup)
    camera.load_password()
    with ThreadingHTTPServer(("127.0.0.1",0),Panel) as server:
        server.host = "127.0.0.1:"+str(server.server_port)
        server.token = secrets.token_urlsafe(32)
        server.camera = camera
        url = "http://"+server.host+"/#"+server.token
        threading.Thread(target=server.serve_forever,daemon=True).start()
        worker = threading.Thread(target=camera.work,daemon=True)
        worker.start()
        try:
            if not opts.tray:
                webbrowser.open(url)
            tray(url,camera)
        finally:
            camera.closed.set()
            camera.wake.set()
            worker.join(timeout=15)
            server.shutdown()
    win32api.CloseHandle(mutex)


if __name__ == "__main__":
    main()
