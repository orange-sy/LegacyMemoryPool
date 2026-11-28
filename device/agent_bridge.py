"""Receive voice-confirmed HoloCubic jobs and forward them to enabled desktop apps."""

import argparse
from contextlib import closing
import copy
import hmac
import ipaddress
import json
import os
from pathlib import Path
import re
import secrets
import shutil
import sqlite3
import subprocess
from threading import Event, Lock, Thread
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.request import HTTPRedirectHandler, ProxyHandler, Request, build_opener, urlopen


APPS = ("codex", "dsh", "workbuddy")
LOCAL_NETS = tuple(ipaddress.ip_network(n) for n in ("10.0.0.0/8", "172.16.0.0/12", "192.168.0.0/16", "127.0.0.1/32"))
WORKBUDDY = "https://www.workbuddy.cn/openapi/v2/localassistant/message"
DSH_ENTRY = "resources/app.asar/dsh/node_modules/@deepseek-ai/dsh-desktop-host/lib/cli.js"


class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def default_config():
    dsh = Path(os.environ.get("LOCALAPPDATA", "")) / "Programs/DeepSeek Harness/DeepSeek Harness.exe"
    return {"device": "", "key": secrets.token_hex(32), "apps": {
        "codex": {"enabled": False, "exe": shutil.which("codex.exe") or "", "workspace": ""},
        "dsh": {"enabled": False, "exe": str(dsh) if dsh.is_file() else "", "workspace": ""},
        "workbuddy": {"enabled": False, "token": ""},
    }}


def validate_config(data, prior):
    result = copy.deepcopy(prior)
    device = data["device"].strip()
    if device:
        addr = ipaddress.IPv4Address(device)
        if not any(addr in net for net in LOCAL_NETS):
            raise ValueError("请输入 HoloCubic 的局域网 IPv4 地址。")
    result["device"] = device
    for name in APPS:
        entry = data["apps"][name]
        saved = result["apps"][name]
        saved["enabled"] = entry.get("enabled") is True
        if name == "workbuddy":
            token = entry.get("token", "").strip()
            if token:
                if not re.fullmatch(r"[\x21-\x7e]{1,5000}", token):
                    raise ValueError("WorkBuddy 访问令牌格式无效。")
                saved["token"] = token
            if entry.get("forget") is True:
                saved["token"] = ""
            if saved["enabled"] and not saved["token"]:
                raise ValueError("请填写 WorkBuddy 授权后的访问令牌。")
        else:
            for field in ("exe", "workspace"):
                saved[field] = entry.get(field, "").strip()
            exe, workspace = Path(saved["exe"]), Path(saved["workspace"])
            if saved["enabled"] and (not exe.is_absolute() or exe.suffix.lower() != ".exe" or not exe.is_file()
                                     or not workspace.is_absolute() or not workspace.is_dir()):
                raise ValueError(f"{name} 需要有效的 EXE 路径和工作目录。")
    if not device and any(app["enabled"] for app in result["apps"].values()):
        raise ValueError("请先填写 HoloCubic 地址。")
    return result


def cli_command(app, settings, task):
    exe = Path(settings["exe"])
    env = os.environ.copy()
    if app == "codex":
        args = [str(exe), "exec", "--sandbox", "workspace-write", "-"]
        return args, task, env
    if exe.name.lower() == "deepseek harness.exe":
        env["ELECTRON_RUN_AS_NODE"] = "1"
        args = [str(exe), "--expose-internals", str(exe.parent / DSH_ENTRY)]
    else:
        args = [str(exe)]
    return [*args, "--profile", "headless", "-"], task, env


def dispatch(app, settings, task):
    if app == "workbuddy":
        body = json.dumps({"content": task, "msg_type": "text"}, ensure_ascii=False).encode()
        request = Request(WORKBUDDY, data=body, headers={
            "Authorization": "Bearer " + settings["token"], "Content-Type": "application/json",
        })
        with urlopen(request, timeout=20) as response:
            value = json.load(response)
        return "WorkBuddy 已接受消息" if value.get("code") == 0 else "WorkBuddy 拒绝了消息"
    args, stdin, env = cli_command(app, settings, task)
    with subprocess.Popen(args, cwd=settings["workspace"], env=env, shell=False,
                          stdin=subprocess.PIPE if stdin is not None else subprocess.DEVNULL,
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                          creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)) as process:
        try:
            process.communicate(stdin.encode("utf-8") if stdin is not None else None, timeout=900)
        except subprocess.TimeoutExpired:
            process.kill()
            process.wait()
            return "应用执行超时"
        return "应用执行结束" if process.returncode == 0 else f"应用退出，代码 {process.returncode}"


class Bridge:
    def __init__(self, folder):
        self.folder = folder
        self.folder.mkdir(parents=True, exist_ok=True)
        self.file = folder / "bridge.json"
        self.db = folder / "jobs.sqlite3"
        self.lock = Lock()
        self.stop = Event()
        self.peer = secrets.token_hex(12)
        self.ack = ""
        self.busy = False
        self.status = "请配置 HoloCubic 和目标应用。"
        self.config = json.loads(self.file.read_text("utf-8")) if self.file.exists() else default_config()
        self._save(self.config)
        self.device_http = build_opener(ProxyHandler({}), NoRedirect())
        with closing(sqlite3.connect(self.db)) as conn, conn:
            conn.execute("CREATE TABLE IF NOT EXISTS jobs (id TEXT PRIMARY KEY, app TEXT, task TEXT, status TEXT)")
            conn.execute("UPDATE jobs SET status='桥接已重启，请到目标应用查看' WHERE status='已领取'")

    def _save(self, value):
        staged = self.file.with_suffix(".tmp")
        staged.write_text(json.dumps(value, ensure_ascii=False, indent=2), encoding="utf-8")
        staged.replace(self.file)

    def configure(self, data):
        with self.lock:
            updated = validate_config(data, self.config)
            self._save(updated)
            self.config = updated

    def public(self):
        with self.lock:
            data = copy.deepcopy(self.config)
            data["status"] = self.status
        data.pop("key")
        app = data["apps"]["workbuddy"]
        app["token_set"] = bool(app.pop("token"))
        with closing(sqlite3.connect(self.db)) as conn:
            data["jobs"] = conn.execute("SELECT app, task, status FROM jobs ORDER BY rowid DESC LIMIT 8").fetchall()
        return data

    def pair_file(self):
        with self.lock:
            return {"key": self.config["key"]}

    def claim(self, job, config):
        if not isinstance(job, dict) or self.busy:
            return
        job_id, app, task = job.get("id"), job.get("app"), job.get("task")
        if not isinstance(job_id, str) or not re.fullmatch(r"[0-9a-f]{24}-\d+-\d+", job_id):
            return
        if not isinstance(app, str) or app not in APPS or not config["apps"][app]["enabled"]:
            return
        if not isinstance(task, str) or not 0 < len(task.encode()) <= 360 or not task.isprintable():
            return
        with closing(sqlite3.connect(self.db)) as conn, conn:
            inserted = conn.execute("INSERT OR IGNORE INTO jobs VALUES (?, ?, ?, '已领取')",
                                    (job_id, app, task)).rowcount
        self.ack = job_id
        if not inserted:
            return
        self.busy = True
        Thread(target=self.execute, args=(job_id, app, config["apps"][app], task), daemon=True).start()

    def execute(self, job_id, app, settings, task):
        try:
            result = dispatch(app, settings, task)
        except (OSError, ValueError) as error:
            result = f"转发失败（{type(error).__name__}）"
        try:
            with closing(sqlite3.connect(self.db)) as conn, conn:
                conn.execute("UPDATE jobs SET status=? WHERE id=?", (result, job_id))
        finally:
            with self.lock:
                self.busy = False

    def poll_once(self):
        with self.lock:
            cfg = copy.deepcopy(self.config)
            busy = self.busy
        if not cfg["device"]:
            return "请填写 HoloCubic 的局域网 IP。"
        payload = {"key": cfg["key"], "peer": self.peer, "ack": self.ack, "busy": busy,
                   "apps": {name: cfg["apps"][name]["enabled"] for name in APPS}}
        url = "http://" + cfg["device"] + "/xiaozhi-service/api/pool-agent"
        req = Request(url, data=json.dumps(payload).encode(), headers={"Content-Type": "application/json"})
        with self.device_http.open(req, timeout=4) as response:
            data = json.load(response)
        if data.get("ok") is not True:
            return "HoloCubic 没有确认桥接。"
        self.ack = ""
        with self.lock:
            if cfg == self.config:
                self.claim(data.get("job"), cfg)
            return "已连接 HoloCubic" + ("，正在运行任务。" if self.busy else "，等待语音任务。")

    def process(self):
        while not self.stop.is_set():
            try:
                state = self.poll_once()
            except (OSError, ValueError):
                state = "暂未连上。确认鱼缸正在运行且已上传配对文件并重开小智服务。"
            with self.lock:
                self.status = state
            self.stop.wait(2)


def serve(bridge, port):
    host = f"127.0.0.1:{port}"
    nonce = secrets.token_urlsafe(20)
    page = Path(__file__).with_name("agent_bridge.html").read_text("utf-8").replace("__FORM_NONCE__", nonce)

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def send(self, status, content, mime="application/json; charset=utf-8", download=None):
            body = content.encode("utf-8") if isinstance(content, str) else json.dumps(content, ensure_ascii=False).encode()
            self.send_response(status)
            self.send_header("Content-Type", mime)
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.send_header("X-Frame-Options", "DENY")
            self.send_header("Cross-Origin-Resource-Policy", "same-origin")
            if download:
                self.send_header("Content-Disposition", f'attachment; filename="{download}"')
            self.end_headers()
            self.wfile.write(body)

        def authorized(self):
            return hmac.compare_digest(self.headers.get("X-Bridge-Form", ""), nonce)

        def do_GET(self):
            if self.headers.get("Host") != host:
                self.send(403, {})
            elif self.path == "/":
                self.send(200, page, "text/html; charset=utf-8")
            elif self.authorized() and self.path == "/config":
                self.send(200, bridge.public())
            elif self.authorized() and self.path == "/pair":
                self.send(200, bridge.pair_file(), download="pool-agent-link.json")
            else:
                self.send(404, {})

        def do_POST(self):
            if self.headers.get("Host") != host or not self.authorized():
                self.send(403, {})
                return
            if self.path != "/config":
                self.send(404, {})
                return
            try:
                size = int(self.headers.get("Content-Length", "0"))
                if not 0 < size <= 16000:
                    raise ValueError("配置请求大小无效。")
                bridge.configure(json.loads(self.rfile.read(size)))
                self.send(200, {"ok": True})
            except (AttributeError, KeyError, TypeError, ValueError) as error:
                self.send(400, {"error": str(error)})

    with ThreadingHTTPServer(("127.0.0.1", port), Handler) as server:
        Thread(target=bridge.process, daemon=True).start()
        print(f"海螺电脑桥接  http://{host}/", flush=True)
        try:
            server.serve_forever()
        finally:
            bridge.stop.set()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    default = Path(os.environ.get("LOCALAPPDATA", str(Path.home()))) / "LegacyMemoryPool/agent-bridge"
    parser.add_argument("--data", type=Path, default=default)
    parser.add_argument("--port", type=int, default=8876)
    args = parser.parse_args()
    serve(Bridge(args.data), args.port)
