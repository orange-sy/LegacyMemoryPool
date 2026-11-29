"""Exercise the HoloCubic conch page with mocked board responses in Chromium."""

from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from queue import Queue
import os
import shutil
import subprocess
import tempfile
import threading

ROOT = Path(__file__).resolve().parents[1] / 'device/pool/web'
PAGE = r"""<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<link rel="stylesheet" href="/style.css"><link rel="stylesheet" href="/conch.css">
<main id="root"></main><script src="/conch.js"></script><script>
(async () => {
  const el = id => document.querySelector('[data-id="' + id + '"]');
  const hasStatus = text => el('xzState').textContent.includes(text);
  const current = id => el(id).getAttribute('aria-current') === 'step';
  const check = (ok, message) => { if (!ok) throw Error(message); };
  const wait = async predicate => {
    for (let i = 0; i < 180; i++) {
      if (predicate()) return;
      await new Promise(resolve => setTimeout(resolve, 25));
    }
    throw Error('状态更新超时');
  };
  let board = {installed:false, running:false, active:false, state:'idle', activation:''};
  let online = true, actions = [], wakeCalls = [], micCalls = [];
  let wakeEnabled = true, rejectWakeWrite = false;
  const api = {
    online: () => online,
    xiaozhi: async action => {
      if (action === 'start') { actions.push(action); board.active = true; board.state = 'listening'; }
      if (action === 'stop') { actions.push(action); board.active = false; board.state = 'idle'; }
      return {...board, wakeEnabled};
    },
    wake: async (action, enabled) => {
      wakeCalls.push(action);
      if (action === 'set') {
        if (rejectWakeWrite) throw Error('write failed');
        wakeEnabled = enabled;
      }
      return {state: action === 'test' ? 'listening' : action === 'stop' ? 'ready' :
        wakeCalls.includes('test') ? 'matched' : 'ready', enabled: wakeEnabled};
    },
    microphone: async action => {
      micCalls.push(action);
      if (action !== 'audio') return {state:'ready'};
      const pcm = new DataView(new ArrayBuffer(48));
      pcm.setUint32(0, 0x52494646);
      pcm.setUint32(8, 0x57415645);
      pcm.setUint16(22, 1, true);
      pcm.setUint32(24, 16000, true);
      pcm.setUint16(34, 16, true);
      pcm.setUint32(36, 0x64617461);
      pcm.setUint32(40, 4, true);
      pcm.setInt16(44, 1000, true);
      return pcm.buffer;
    },
  };
  PoolConch.mount(root,api);
  await wait(() => hasStatus('未安装'));
  check(el('guide').open && current('guideDevice') && el('xzConfig').hidden,
    '安装提示或本机链接状态不正确');
  board = {...board, installed:true, running:true, activation:'checking'};
  await wait(() => hasStatus('检查设备绑定'));
  check(el('xzAction').hidden, '激活状态未知时不应显示开始按钮');
  board.activation = 'code';
  await wait(() => hasStatus('等待绑定'));
  check(current('guideBind') && !el('xzConfig').hidden, '绑定步骤未随状态更新');
  check(el('xzConfig').pathname === '/xiaozhi-service/' &&
    document.querySelector('a[href="https://xiaozhi.me/console/"]'), '配置链接不正确');
  board.activation = 'done';
  await wait(() => !el('xzAction').hidden);
  check(current('guideTest'), '未切换到验收步骤');
  check(!el('wakeSwitch').disabled && el('wakeSwitch').checked, '未显示设备的唤醒设置');
  check(!el('diagnostics').open && !wakeCalls.length, '诊断应折叠并按需检查模型');
  rejectWakeWrite = true;
  el('wakeSwitch').click();
  await wait(() => el('wakeSettingStatus').textContent.includes('未能保存'));
  check(el('wakeSwitch').checked && !el('wakeSwitch').disabled, '保存失败时应恢复设备上的设置');
  rejectWakeWrite = false;
  el('wakeSwitch').click();
  await wait(() => el('wakeSettingStatus').textContent === '已关闭');
  check(!el('wakeSwitch').checked && wakeEnabled === false, '关闭状态未写入设备');
  el('xzAction').click();
  await wait(() => el('xzAction').textContent === '结束对话');
  check(hasStatus('聆听'), '未显示聆听');
  el('xzAction').click();
  await wait(() => el('xzAction').textContent === '开始对话');
  check(actions.join() === 'start,stop', '对话按钮未按顺序提交');
  el('diagnostics').open = true;
  await wait(() => !el('wakePanel').hidden);
  el('wakeTest').click();
  await wait(() => el('wakeStatus').textContent.includes('已在本地识别'));
  el('micStart').click();
  await wait(() => !el('micResult').hidden);
  check(micCalls.join() === 'start,audio' && el('micDownload').href.startsWith('blob:'),
    '麦克风录音未正常返回');
  for (const width of [390, 768, 1280]) {
    root.style.width = width + 'px';
    check(root.scrollWidth <= width + 1, '页面组件溢出宽度 ' + width);
  }
  online = false;
  await wait(() => !el('xzRetry').hidden);
  online = true;
  el('xzRetry').click();
  await wait(() => hasStatus('待机'));
  PoolConch.unmount();
  PoolConch.mount(root,api);
  await wait(() => hasStatus('待机'));
  check(!el('guide').open && !el('diagnostics').open, '已绑定设备的日常页面应保持简洁');
  check(!el('wakeSwitch').checked && !el('wakeSwitch').disabled, '重新进入应读取已保存的关闭状态');
  el('wakeSwitch').click();
  await wait(() => el('wakeSettingStatus').textContent === '已开启');
  check(wakeEnabled === true, '重新开启未写入设备');
  await fetch('/done', {method:'POST', body:'ok'});
})().catch(error => fetch('/done', {method:'POST', body:error.message}));
</script>"""


def run():
    result = Queue()

    class Handler(SimpleHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def do_GET(self):
            if self.path != '/':
                return super().do_GET()
            self.send_response(200)
            self.send_header('Content-Type', 'text/html; charset=utf-8')
            self.end_headers()
            self.wfile.write(PAGE.encode())

        def do_POST(self):
            result.put(self.rfile.read(int(self.headers['Content-Length'])).decode())
            self.send_response(204)
            self.end_headers()

    edge = Path(os.environ.get('ProgramFiles(x86)', '')) / 'Microsoft/Edge/Application/msedge.exe'
    browser = shutil.which('chromium') or shutil.which('chrome') or str(edge)
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
        with ThreadingHTTPServer(('127.0.0.1', 0), partial(Handler, directory=ROOT)) as server:
            threading.Thread(target=server.serve_forever, daemon=True).start()
            url = 'http://127.0.0.1:' + str(server.server_port)
            process = subprocess.Popen(
                [browser, '--headless=new', '--disable-gpu', '--disable-background-networking',
                 '--no-first-run', '--user-data-dir=' + profile, url],
                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
            )
            try:
                message = result.get(timeout=35)
                assert message == 'ok', message
                print('Conch setup, activation, wake setting, conversation, reconnect, diagnostics and layout passed.')
            finally:
                process.terminate()
                process.wait(timeout=10)
                server.shutdown()


if __name__ == '__main__':
    run()
