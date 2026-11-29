/* Stock Xiaozhi session controls and local microphone diagnostics. */
(() => {
  'use strict';
  let detach;
  function recordingInfo(wav) {
    const pcm = new DataView(wav);
    if (pcm.byteLength < 44 || pcm.getUint32(0) !== 0x52494646 ||
        pcm.getUint32(8) !== 0x57415645 || pcm.getUint32(36) !== 0x64617461 ||
        pcm.getUint32(24, true) !== 16000 || pcm.getUint16(22, true) !== 1 ||
        pcm.getUint16(34, true) !== 16) throw Error("录音格式无效，请重新录制。");
    const size = pcm.getUint32(40, true);
    if (!size || size % 2 || size !== pcm.byteLength - 44)
      throw Error("录音传输不完整，请重新录制。");
    let peak = 0, sum = 0, squared = 0, clipped = 0;
    for (let i = 44; i < pcm.byteLength; i += 2) {
      const sample = pcm.getInt16(i, true), absolute = Math.abs(sample);
      peak = Math.max(peak, absolute);
      sum += sample;
      squared += sample * sample;
      if (absolute >= 32760) clipped++;
    }
    const count = size / 2, mean = sum / count;
    const rms = Math.sqrt(Math.max(0, squared / count - mean * mean));
    const level = (value) => value ? (20 * Math.log10(value / 32768)).toFixed(1) + " dBFS" : "无";
    const summary = (count / 16000).toFixed(1) + " 秒 · 峰值 " + level(peak) + " · 平均电平 " + level(rms);
    if (!rms) return summary + "。录音中没有可辨认的声音变化。";
    if (clipped) return summary + "。检测到 " + clipped + " 个削波采样点。";
    if (peak < 150) return summary + "。录音信号很弱，可靠近设备再试一次。";
    return summary + "。可用下方播放器回听。";
  }
  function mount(root, api) {
    if (detach) detach();
    const template = document.createElement('template');
    template.innerHTML = `
      <section class="pool-conch" aria-label="神奇海螺">
        <section class="card conch-status" aria-label="语音对话">
          <div>
            <h3 data-id="xzState" role="status">正在检查小智服务</h3>
            <p data-id="xzHelp">语音收听和播放都在 HoloCubic 上进行。</p>
          </div>
          <button class="primary" type="button" data-id="xzAction" hidden>开始对话</button>
          <button type="button" data-id="xzRetry" hidden>重新检查</button>
        </section>

        <section class="card conch-wake" data-id="wakeSettings" hidden>
          <label class="conch-wake-label">
            <span>
              <strong>语音唤醒</strong>
              <small id="conch-wake-help">说「神奇海螺」打开对话。关闭后仍可后倾设备或点「开始对话」。</small>
            </span>
            <input type="checkbox" role="switch" data-id="wakeSwitch" aria-label="语音唤醒" aria-describedby="conch-wake-help" disabled>
          </label>
          <small data-id="wakeSettingStatus" role="status">正在读取设备设置…</small>
        </section>

        <details class="card conch-details" data-id="guide">
          <summary>小智 AI 配置引导</summary>
          <ol class="conch-steps">
            <li data-id="guideDevice">
              <h3>安装并启动小智服务</h3>
              <p>让 HoloCubic 连上可访问互联网的 Wi-Fi，手机或电脑连同一局域网。设备未安装小智时，从原厂应用商店安装「小智服务」，再打开鱼缸。</p>
              <a data-id="xzConfig" href="/xiaozhi-service/" target="_blank" rel="noopener noreferrer" hidden>打开本机小智服务设置</a>
            </li>
            <li data-id="guideBind">
              <h3>绑定到自己的小智账号</h3>
              <p>在本机小智设置的「配对与设备身份」找六位配对码。没有显示时点「重试当前身份」。登录小智控制台，在智能体页面点「添加设备」，输入这六位码并按提示完成接入。</p>
              <p>已绑定的设备可以跳过这一步。绑定后，可在所属智能体的「配置」里修改角色、模型和音色。保存后开启一轮新对话。</p>
              <a href="https://xiaozhi.me/console/" target="_blank" rel="noopener noreferrer">登录小智控制台</a>
            </li>
            <li data-id="guideTest">
              <h3>试一次对话和唤醒</h3>
              <p>回到本页，点「开始对话」。等设备显示「正在聆听」，问「一加一等于几？」。听到回答后结束对话，打开「语音唤醒」，回鱼缸说「神奇海螺」，再问一次。</p>
              <p>如果按钮能对话，语音诊断也能识别唤醒词，但说唤醒词后没有开启对话，请检查鱼缸配套的小智服务补丁。</p>
            </li>
          </ol>
          <details class="conch-optional">
            <summary>用语音把任务交给电脑应用</summary>
            <p>在目标电脑运行项目附带的桥接程序，并在本机网页启用 Codex、DSH 或 WorkBuddy。完成配对后，说出应用名和要交代的任务，等海螺复述，再说「确认执行」或「取消命令」。</p>
            <a href="http://127.0.0.1:8876/" target="_blank" rel="noopener noreferrer">打开本机电脑桥接</a>
          </details>
        </details>

        <details class="card conch-details" data-id="diagnostics" hidden>
          <summary>语音诊断</summary>
          <section class="conch-diagnostic" data-id="micPanel" aria-label="麦克风测试" hidden>
            <h3>麦克风测试</h3>
            <p>录制约 4 秒板载麦克风音频，可在本页回听。</p>
            <div class="conch-actions">
              <button type="button" data-id="micStart">开始录音</button>
              <button type="button" data-id="micCancel" hidden>取消录音</button>
            </div>
            <p data-id="micStatus" role="status"></p>
            <div data-id="micResult" hidden>
              <audio aria-label="板载麦克风测试录音" data-id="micPlayer" controls preload="metadata"></audio>
              <a data-id="micDownload" download="HoloCubic-麦克风测试.wav">下载 WAV</a>
            </div>
          </section>
          <section class="conch-diagnostic" data-id="wakePanel" aria-label="本地唤醒测试" hidden>
            <h3>本地唤醒测试</h3>
            <p>检查设备能否听出「神奇海螺」，测试时不发起联网对话。</p>
            <p data-id="wakeStatus" role="status">正在读取设备上的模型…</p>
            <div class="conch-actions">
              <button type="button" data-id="wakeTest">测试「神奇海螺」</button>
              <button type="button" data-id="wakeStop" hidden>停止测试</button>
            </div>
          </section>
        </details>
      </section>`;
    const section = template.content.firstElementChild;
    root.appendChild(section);
    const el = Object.fromEntries(Array.from(section.querySelectorAll('[data-id]'), node => [node.dataset.id, node]));
    let active = true;
    let micJob, micUrl;
    el.wakeSettings.hidden = typeof api.wake !== "function";
    el.micPanel.hidden = typeof api.microphone !== "function";
    el.diagnostics.hidden = el.micPanel.hidden && typeof api.wake !== "function";
    async function cancelMic(job) {
      if (!job) return;
      job.cancelled = true;
      if (job.owned) {
        job.owned = false;
        await api.microphone("cancel").catch(() => {});
      }
    }
    function clearMicResult() {
      if (micUrl) {
        el.micPlayer.pause();
        el.micPlayer.removeAttribute("src");
        el.micPlayer.load();
        el.micDownload.removeAttribute("href");
        URL.revokeObjectURL(micUrl);
        micUrl = null;
      }
      el.micResult.hidden = true;
    }
    el.micCancel.onclick = () => {
      el.micCancel.hidden = true;
      el.micStatus.textContent = "录音已取消。";
      cancelMic(micJob);
    };
    el.micStart.onclick = async () => {
      if (micJob) return;
      if (!api.online()) {
        el.micStatus.textContent = "请先连接鱼缸。";
        return;
      }
      const job = micJob = {cancelled:false, owned:false};
      clearMicResult();
      el.micStart.disabled = true;
      el.micStatus.textContent = "正在打开板载麦克风…";
      try {
        let {state} = await api.microphone("start");
        job.owned = true;
        if (!active || job.cancelled) return;
        if (state === "recording") {
          el.micCancel.hidden = false;
          el.micStatus.textContent = "正在录音，请靠近设备说话。";
        }
        while (state === "recording") {
          await new Promise((resolve) => setTimeout(resolve, 350));
          if (!active || job.cancelled) return;
          ({state} = await api.microphone("status"));
        }
        if (!active || job.cancelled) return;
        if (state !== "ready") throw Error(state === "no-samples"
          ? "设备没有收到足够的麦克风采样。"
          : "设备无法打开麦克风或录音中断。");
        el.micStatus.textContent = "正在接收录音…";
        const wav = await api.microphone("audio");
        job.owned = false;
        if (!active || job.cancelled) return;
        el.micStatus.textContent = recordingInfo(wav);
        micUrl = URL.createObjectURL(new Blob([wav], {type:"audio/wav"}));
        el.micPlayer.src = el.micDownload.href = micUrl;
        el.micResult.hidden = false;
      } catch (error) {
        if (active && !job.cancelled) el.micStatus.textContent = error.status === 409
          ? "设备麦克风正在使用，请结束当前语音或唤醒测试后再试。"
          : (error.message || "未能完成录音。");
      } finally {
        await cancelMic(job);
        micJob = null;
        if (active) {
          el.micStart.disabled = false;
          el.micCancel.hidden = true;
        }
      }
    };
    let xzTimer, xzPending, xzActing = false, guideSeen = false;
    let wakeTimer, wakeBusy = false;
    let voiceWakeEnabled, wakeSaving = false;
    function showWakeSetting(enabled) {
      const known = typeof enabled === "boolean";
      if (voiceWakeEnabled !== enabled || el.wakeSwitch.disabled) {
        el.wakeSettingStatus.textContent = known ? (enabled ? "已开启" : "已关闭") : "设备未返回唤醒设置。";
      }
      voiceWakeEnabled = enabled;
      el.wakeSwitch.checked = enabled === true;
      el.wakeSwitch.disabled = !known;
    }
    el.wakeSwitch.onchange = async () => {
      const enabled = el.wakeSwitch.checked;
      wakeSaving = true;
      el.wakeSwitch.disabled = true;
      el.wakeSettingStatus.textContent = "正在保存…";
      try {
        if (xzPending) await xzPending.catch(() => {});
        if (!active) return;
        const response = await api.wake("set", enabled);
        if (response.enabled !== enabled) throw Error("Voice wake setting did not apply");
        if (active) showWakeSetting(response.enabled);
      } catch {
        if (active) {
          showWakeSetting(voiceWakeEnabled);
          el.wakeSettingStatus.textContent = "未能保存，请重试。";
        }
      } finally {
        wakeSaving = false;
      }
    };
    async function wake(action = "status") {
      if (!active || wakeBusy || !api.online() || !api.wake) return;
      wakeBusy = true;
      clearTimeout(wakeTimer);
      try {
        const {state} = await api.wake(action);
        if (!active) return;
        el.wakePanel.hidden = false;
        const testing = state === "listening";
        el.wakeTest.disabled = testing || state === "unavailable";
        el.wakeStop.hidden = !testing;
        el.wakeStatus.textContent = {
          ready:"唤醒模型已就绪。",
          listening:"请对设备说「神奇海螺」，也可以紧接着说一句问题。",
          matched:"设备已在本地识别到「神奇海螺」。",
          missed:"本次没有识别到唤醒词。",
          busy:"麦克风正在用于语音对话，结束后可测试。",
          unavailable:"设备未加载唤醒模型。",
        }[state] || "等待设备。";
        if (testing) wakeTimer = setTimeout(wake, 450);
      } catch (_) {
        if (active && !el.wakePanel.hidden) {
          el.wakeStatus.textContent = "未收到设备的测试状态。";
          el.wakeTest.disabled = false;
          el.wakeStop.hidden = true;
        }
      } finally {
        wakeBusy = false;
      }
    }
    el.wakeTest.onclick = () => wake("test");
    el.wakeStop.onclick = () => wake("stop");
    el.diagnostics.ontoggle = () => {
      if (el.diagnostics.open && el.wakePanel.hidden) wake();
    };
    function setStatus(title, help) {
      if (el.xzState.textContent !== title) el.xzState.textContent = title;
      if (el.xzHelp.textContent !== help) el.xzHelp.textContent = help;
    }
    function scheduleStatus() {
      clearTimeout(xzTimer);
      if (active) xzTimer = setTimeout(xzStatus, 1200);
    }
    function offline() {
      el.xzAction.hidden = el.xzConfig.hidden = true;
      el.xzRetry.hidden = false;
      if (!wakeSaving) {
        el.wakeSwitch.disabled = true;
        el.wakeSettingStatus.textContent = "暂时无法连接设备。";
      }
      setStatus('暂时无法读取设备状态', '确认浏览器与 HoloCubic 在同一局域网，并保持鱼缸运行。');
    }
    async function xzStatus() {
      if (!active || xzPending || xzActing) return;
      if (!api.online() || typeof api.xiaozhi !== 'function') {
        offline();
        scheduleStatus();
        return;
      }
      const readWakeSetting = !wakeSaving;
      xzPending = api.xiaozhi('status');
      try {
        const state = await xzPending;
        if (active && !xzActing) {
          if (readWakeSetting && !wakeSaving) showWakeSetting(state.wakeEnabled);
          showXiaozhi(state);
        }
        if (active && el.diagnostics.open && el.wakePanel.hidden) wake();
      } catch {
        if (active && !xzActing) offline();
      } finally {
        xzPending = null;
        scheduleStatus();
      }
    }
    function showXiaozhi(state) {
      const phases = {
        idle: '海螺待机', listening: '正在聆听', speaking: '正在回答',
        connecting: '正在连接小智', thinking: '正在思考',
        timeout: '连接超时', 'connection-failed': '连接失败', 'start-failed': '服务未能启动',
      };
      el.xzConfig.hidden = !state.running;
      el.xzRetry.hidden = true;
      const talking = state.active === true;
      const activationNeeded = ['pending', 'code', 'unactivated'].includes(state.activation);
      const serviceReady = state.installed && state.running;
      const activationFailed = ['failed', 'need_config'].includes(state.activation);
      const paired = ['done', 'custom'].includes(state.activation);
      const checking = serviceReady && !paired && !activationNeeded && !activationFailed;
      const available = serviceReady && (talking || paired);
      const stage = !serviceReady ? el.guideDevice : paired ? el.guideTest : el.guideBind;
      for (const step of [el.guideDevice, el.guideBind, el.guideTest]) {
        if (step === stage) step.setAttribute('aria-current', 'step');
        else step.removeAttribute('aria-current');
      }
      if (!guideSeen && !checking) {
        guideSeen = true;
        if (!available) el.guide.open = true;
      }
      el.xzAction.hidden = !available;
      el.xzAction.disabled = false;
      el.xzAction.dataset.action = talking ? 'stop' : 'start';
      el.xzAction.textContent = talking ? '结束对话' : '开始对话';
      if (!state.installed) setStatus('尚未安装小智服务', '按下方引导在 HoloCubic 上安装。');
      else if (!state.running) setStatus('小智服务未运行', '在设备上启动小智服务，或重新打开鱼缸。');
      else if (activationNeeded) setStatus('等待绑定设备', '在本机小智设置查看配对码，再到自己的小智控制台添加设备。');
      else if (activationFailed) setStatus('小智激活失败', '确认设备能访问互联网，然后在本机小智设置重试当前身份。');
      else if (checking) setStatus('正在检查设备绑定', '本机小智服务已运行，正在读取绑定状态。');
      else setStatus(phases[state.state] || (talking ? '对话中' : '小智服务已连接'),
        talking ? '对话使用 HoloCubic 的麦克风和扬声器。' :
        ['timeout', 'connection-failed', 'start-failed'].includes(state.state)
          ? '检查设备能否访问互联网，再点「开始对话」重试。'
          : state.wakeEnabled === false ? '语音唤醒已关闭。可后倾设备或点击「开始对话」。'
          : '对着设备说「神奇海螺」，等它开始聆听后再提问。');
    }
    el.xzAction.onclick = async () => {
      if (xzActing) return;
      xzActing = true;
      const action = el.xzAction.dataset.action;
      el.xzAction.disabled = true;
      setStatus(action === 'start' ? '正在开启对话' : '正在结束对话', '请稍候。');
      try {
        if (xzPending) await xzPending.catch(() => {});
        if (!active) return;
        const state = await api.xiaozhi(action);
        if (active) showXiaozhi(state);
      } catch (error) {
        if (!active) return;
        if (error.status === 409) {
          setStatus('麦克风正在使用', '请先结束录音或唤醒测试，再开始对话。');
          el.xzAction.disabled = false;
        } else offline();
      } finally {
        xzActing = false;
        scheduleStatus();
      }
    };
    el.xzRetry.onclick = xzStatus;
    xzStatus();
    detach = () => {
      active = false;
      clearTimeout(xzTimer); clearTimeout(wakeTimer);
      cancelMic(micJob);
      clearMicResult();
      detach = null; section.remove();
    };
  }
  window.PoolConch = { mount, unmount() { if (detach) detach(); } };
})();
