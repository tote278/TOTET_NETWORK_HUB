"""System Tray agent for Camera Studio on the MASTER Dashboard."""
import argparse
import http.client
import json
import os
from pathlib import Path
import re
import subprocess
import threading
import time

from one_click_camera import Camera, Master, MasterError


class AgentConnection(Master):
    def request(self, route, payload=None, binary=False):
        endpoints = {"auth/login":"bridge/login", "vision/status":"bridge/vision_status",
                     "vision/control":"bridge/vision", "vision/chunk":"bridge/chunk"}
        route = endpoints.get(route,route)
        conn = http.client.HTTPConnection(self.ip, timeout=18 if route == "bridge/login" else 3,
                                          source_address=(self.local,0))
        headers = {"Authorization":"Bearer "+self.cookie}
        if isinstance(payload,dict):
            headers["Content-Type"] = "application/json"
            payload = json.dumps(payload).encode()
        else:
            headers["Content-Type"] = "application/octet-stream"
        try:
            conn.request("GET" if payload is None else "POST","/api/v1/"+route,payload,headers)
            reply = conn.getresponse()
            body = json.loads(reply.read(8192))
            if reply.status != 200:
                raise MasterError(reply.status,body.get("error","bridge_http_"+str(reply.status)))
            if route == "bridge/login":
                token = body.get("token","")
                if not re.fullmatch("[a-f0-9]{64}",token):
                    raise OSError("bridge_auth_invalid")
                self.cookie = token
            return body
        finally:
            conn.close()


class Agent(Camera):
    def __init__(self, directory, project, startup):
        super().__init__(directory,project,startup)
        self.running = False  # The Dashboard grants access to the webcam.
        self.phase = "ready"
        self.next_login = 0
        self.revision = None
        self.pending_stop = False
        self.opened = False
        self.camera_retry_after = 0
        self.lan_attempts = 0
        self.pause_reason = None
        self.model_retry_after = 0

    def authenticate(self, password):
        import win32crypt
        from one_click_camera import private_file
        ip, local = self.discover()
        connection = AgentConnection(ip,local)
        connection.login(password)
        result = connection.request("bridge/sync",{"phase":"ready"})
        if "revision" not in result:
            raise OSError("bridge_api_missing")
        private_file(self.secret_path,win32crypt.CryptProtectData(password.encode(),"TOTET MASTER",None,None,None,1))
        self.master, self.password = connection, password

    def advance(self):
        if not self.password:
            self.phase = "pair_required"
            self.close_camera()
            return
        try:
            ip,local = self.discover()
        except OSError:
            self.phase = "route_missing"
            self.pending_stop = self.opened
            self.close_camera()
            return
        if self.prefs["ip"] != ip:
            self.prefs["ip"] = ip
            self.save()
        if not self.master or (self.master.ip,self.master.local) != (ip,local):
            self.master = AgentConnection(ip,local)
            self.next_login = 0
            self.pending_stop = self.opened
        if not self.master.cookie:
            if time.monotonic() < self.next_login:
                return
            self.next_login = time.monotonic()+20
            self.master.login(self.password)
        desired = self.master.request("bridge/sync",{"phase":self.phase})
        wanted = desired["wanted"]
        revision = desired["revision"]
        if revision != self.revision:
            self.pending_stop = self.pending_stop or self.opened
            self.revision = revision
            self.camera_retry_after = 0
            self.lan_attempts = 0
            self.pause_reason = None
        if not wanted:
            self.close_camera()
            if self.opened or self.pending_stop:
                self.master.command("stop")
            self.opened = self.pending_stop = False
            self.phase = "ready"
            return

        status = self.master.request("vision/status")
        if status["source"] == "usb" and status["wanted"]:
            self.close_camera()
            self.phase = "usb_active"
            return
        if self.pending_stop:
            self.close_camera()
            if status["wanted"]:
                self.master.command("stop")
            self.pending_stop = self.opened = False
            self.phase = "starting"
            return
        if self.pause_reason:
            self.phase = self.pause_reason
            return
        if not self.bridge and time.monotonic() < self.camera_retry_after:
            return
        if self.capture and (self.capture.error or
           time.monotonic()-(self.capture.latest[1] if self.capture.latest else self.capture.started)>4):
            self.pending_stop = self.opened
            self.close_camera()
            self.camera_retry_after = time.monotonic()+2
            self.phase = "webcam_no_frames"
            return
        previous = self.bridge
        try:
            self.ensure_camera(ip,local)
        except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
            self.phase = ("port_8765_unavailable" if "LAN" in str(error) else
                          "webcam_missing" if "Jieli" in str(error) else "ffmpeg_unavailable")
            self.camera_retry_after = time.monotonic()+3
            return
        if self.bridge is not previous:
            self.opened = False
        if not self.capture.latest:
            self.phase = "webcam_starting"
            return
        if not self.opened or not status["wanted"]:
            if status["wanted"]:
                self.master.command("stop")
                return
            if status["source"] == "lan":
                self.phase = "stopping"
                return
            self.master.command("lan_start",ip=local,key=self.bridge.key,fps=self.prefs["fps"])
            self.opened = True
            self.camera_retry_after = time.monotonic()+5
            self.phase = "starting"
            return
        if not status["running"]:
            self.phase = status["state"]
            if self.phase in ("lan_auth","lan_offline") and time.monotonic() > max(
               self.camera_retry_after,self.bridge.last_sent+6):
                self.lan_attempts += 1
                self.pending_stop = True
                if self.lan_attempts >= 3:
                    self.pause_reason = self.phase
            return

        self.lan_attempts = 0
        self.phase = "stream"
        if desired["model"]:
            self.prefs["model"] = desired["model"]
            self.ai_requested = True
            if time.monotonic() >= self.model_retry_after:
                try:
                    self.apply_model(status)
                except OSError as error:
                    self.model_retry_after = time.monotonic()+3
                    if "SHA-256" in str(error):
                        self.phase = "model_digest"
                    elif "model đúng" in str(error):
                        self.phase = "model_missing"
                    else:
                        raise

    def work(self):
        try:
            while not self.closed.is_set():
                with self.lock:
                    try:
                        self.advance()
                    except MasterError as error:
                        if error.status == 401 and self.master:
                            self.master.cookie = ""
                        labels = {"invalid_password":"pair_invalid", "authentication_busy":"auth_busy",
                                  "rate_limited":"auth_rate_limit", "camera_busy":"stopping"}
                        self.phase = labels.get(str(error),str(error))
                    except (OSError, ValueError, http.client.HTTPException, subprocess.SubprocessError):
                        self.phase = "master_unreachable"
                self.closed.wait(0.7)
        finally:
            self.close_camera()


RUN_KEY = r"Software\Microsoft\Windows\CurrentVersion\Run"
APP_NAME = "TOTET Camera Bridge"


def autostart(command, toggle=False):
    import winreg
    with winreg.CreateKeyEx(winreg.HKEY_CURRENT_USER,RUN_KEY,0,winreg.KEY_READ|winreg.KEY_WRITE) as key:
        try:
            current = winreg.QueryValueEx(key,APP_NAME)[0]
        except FileNotFoundError:
            current = None
        if toggle:
            if current == command:
                winreg.DeleteValue(key,APP_NAME)
            else:
                winreg.SetValueEx(key,APP_NAME,0,winreg.REG_SZ,command)
        return current == command


def pair_dialog(agent):
    import tkinter as tk
    from tkinter import simpledialog, messagebox
    root = tk.Tk()
    root.withdraw()
    try:
        password = simpledialog.askstring(APP_NAME,"Mật khẩu Dashboard MASTER",show="*",parent=root)
        if password:
            try:
                with agent.lock:
                    agent.authenticate(password)
                messagebox.showinfo(APP_NAME,"Đã ghép nối MASTER.",parent=root)
            except (OSError, MasterError, ValueError, http.client.HTTPException):
                messagebox.showerror(APP_NAME,"Kiểm tra mật khẩu, firmware và mạng LAN của MASTER.",parent=root)
    finally:
        root.destroy()


def main():
    import ctypes
    import win32api
    import win32con
    import win32event
    import win32gui
    args = argparse.ArgumentParser()
    args.add_argument("--project",type=Path,default=Path(__file__).resolve().parents[1])
    args.add_argument("--launcher",type=Path,required=True)
    args.add_argument("--tray",action="store_true")
    opts = args.parse_args()
    mutex = win32event.CreateMutex(None,False,r"Local\TOTET.CameraBridge")
    if win32api.GetLastError() == 183:
        win32api.CloseHandle(mutex)
        return
    directory = Path(os.environ["LOCALAPPDATA"])/"TOTET"/"Camera Bridge"
    agent = Agent(directory,opts.project,f'"{opts.launcher}" --tray')
    try:
        agent.load_password()
    except (OSError,ValueError):  # DPAPI may fail after a Windows account change.
        agent.phase = "pair_required"

    callback = win32con.WM_USER+21
    taskbar = win32gui.RegisterWindowMessage("TaskbarCreated")

    def wndproc(hwnd,msg,wparam,lparam):
        if msg == callback and lparam in (win32con.WM_RBUTTONUP,win32con.WM_LBUTTONUP):
            menu = win32gui.CreatePopupMenu()
            try:
                options = ((1, "Ghép nối MASTER"),(2,"Tự khởi động cùng Windows"),(3,"Thoát Bridge"))
                for command,label in options:
                    flag = win32con.MF_CHECKED if command == 2 and autostart(agent.startup) else 0
                    win32gui.AppendMenu(menu,win32con.MF_STRING|flag,command,label)
                win32gui.SetForegroundWindow(hwnd)
                x,y = win32gui.GetCursorPos()
                chosen = win32gui.TrackPopupMenu(menu,win32con.TPM_RETURNCMD|win32con.TPM_RIGHTBUTTON,x,y,0,hwnd,None)
                if chosen == 1:
                    pair_dialog(agent)
                elif chosen == 2:
                    autostart(agent.startup,toggle=True)
                elif chosen == 3:
                    win32gui.DestroyWindow(hwnd)
            finally:
                win32gui.DestroyMenu(menu)
        elif msg == win32con.WM_TIMER:
            labels = {
                "ready":"Sẵn sàng", "stream":"Đang thu ảnh", "pair_required":"Cần ghép nối",
                "pair_invalid":"Mật khẩu ghép nối sai", "master_unreachable":"Không tới được MASTER",
                "port_8765_unavailable":"Cổng TCP 8765 đang bận", "webcam_missing":"Chưa có webcam Jieli",
                "route_missing":"mDNS hoặc MAC của MASTER chưa xác minh được"
            }
            tip = "TOTET · " + labels.get(agent.phase,agent.phase)
            win32gui.Shell_NotifyIcon(win32gui.NIM_MODIFY,(hwnd,0,win32gui.NIF_TIP,0,0,tip[:63]))
        elif msg == win32con.WM_ENDSESSION and wparam:
            win32gui.DestroyWindow(hwnd)
        elif msg == win32con.WM_DESTROY:
            win32gui.Shell_NotifyIcon(win32gui.NIM_DELETE,(hwnd,0))
            win32gui.PostQuitMessage(0)
        elif msg == taskbar:
            win32gui.Shell_NotifyIcon(win32gui.NIM_ADD,icon)
        return win32gui.DefWindowProc(hwnd,msg,wparam,lparam)

    wc = win32gui.WNDCLASS()
    wc.hInstance = win32api.GetModuleHandle(None)
    wc.lpszClassName = "TOTETCameraAgentTray"
    wc.lpfnWndProc = wndproc
    window = win32gui.CreateWindow(win32gui.RegisterClass(wc),APP_NAME,0,0,0,0,0,0,0,wc.hInstance,None)
    icon = (window,0,win32gui.NIF_ICON|win32gui.NIF_TIP|win32gui.NIF_MESSAGE,callback,
            win32gui.LoadIcon(0,win32con.IDI_APPLICATION),APP_NAME)
    win32gui.Shell_NotifyIcon(win32gui.NIM_ADD,icon)
    ctypes.windll.user32.SetTimer(ctypes.c_void_p(window),1,1000,None)
    worker = threading.Thread(target=agent.work,daemon=True)
    worker.start()
    try:
        win32gui.PumpMessages()
    finally:
        agent.closed.set()
        worker.join(timeout=25)
        win32api.CloseHandle(mutex)


if __name__ == "__main__":
    main()
