"""Verify a voice-approved Lua job reaches the Python bridge exactly once."""

import importlib.util
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import time
from unittest.mock import patch

from lupa import LuaRuntime


ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("conch_bridge", ROOT / "device/agent_bridge.py")
app = importlib.util.module_from_spec(spec)
spec.loader.exec_module(app)


def lua_job(key, peer):
    lua = LuaRuntime(unpack_returned_tuples=True)
    plugin = lua.execute((ROOT / "device/pool/mcp/local-agent.lua").read_text("utf-8"))
    bridge = plugin.new(key, lambda: 100, lambda: True)
    lua_doc = lua.table_from({"key": key, "peer": peer, "apps": lua.table_from({"codex": True})})
    bridge.poll(lua_doc)
    task = "检查测试文件 & 不要修改"
    bridge.voice("heard", "让 Codex 检查测试文件")
    review = bridge.prepare(lua.table_from({"app": "codex", "task": task}))["readback"]
    assert bridge.poll(lua_doc)["job"] is None
    bridge.voice("assistant", review)
    bridge.voice("review-end", None)
    assert bridge.poll(lua_doc)["job"] is None
    bridge.voice("heard", "确认执行。")
    job = dict(bridge.poll(lua_doc)["job"])
    assert job["task"] == task
    return job


def verify():
    with TemporaryDirectory() as stage:
        live = app.Bridge(Path(stage))
        key, peer = live.config["key"], live.peer
        cfg = live.config
        cfg["device"] = "192.168.1.123"
        cfg["apps"]["codex"]["enabled"] = True
        job = lua_job(key, peer)
        for expected in (1, 0):
            with patch.object(app, "dispatch", return_value="应用执行结束") as dispatch:
                with live.lock:
                    live.claim(job, cfg)
                deadline = time.monotonic() + 2
                while live.busy and time.monotonic() < deadline:
                    time.sleep(.01)
                assert not live.busy
                assert dispatch.call_count == expected
                if expected:
                    assert dispatch.call_args.args == ("codex", cfg["apps"]["codex"], job["task"])
        assert "key" not in live.public() and "token" not in live.public()["apps"]["workbuddy"]
        assert len(live.public()["jobs"]) == 1
        args, stdin, _ = app.cli_command("codex", {"exe": "codex.exe"}, job["task"])
        assert args[-1] == "-" and job["task"] not in args and stdin == job["task"]
        args, stdin, _ = app.cli_command("dsh", {"exe": "dsh.exe"}, job["task"])
        assert args == ["dsh.exe", "--profile", "headless", "-"] and stdin == job["task"]
        class FakeResponse:
            def __enter__(self):
                return self
            def __exit__(self, *args):
                pass
            def read(self):
                return b'{"code":0}'
        with patch.object(app, "urlopen", return_value=FakeResponse()) as request:
            assert app.dispatch("workbuddy", {"token": "sample"}, job["task"]) == "WorkBuddy 已接受消息"
            call = request.call_args.args[0]
            assert call.full_url == app.WORKBUDDY
            assert json.loads(call.data) == {"content": job["task"], "msg_type": "text"}
    print("Voice-confirmed dispatch, replay protection, per-app arguments and credential visibility passed.")


if __name__ == "__main__":
    verify()
