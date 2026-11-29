"use strict";
const $ = (id) => document.getElementById(id),
  host = $("content");
const pages = {
  overview: "照料",
  atlas: "图鉴",
  tech: "研究",
  tree: "科技树",
  store: "商店",
  warehouse: "仓库",
  collection: "鱼收藏",
  presets: "预设",
  layout: "鱼缸布置",
  journal: "日志",
  achievements: "成就",
  settings: "设置",
  conch: "神奇海螺",
};
let page = "overview",
  s,
  d,
  tank,
  benthic,
  habitatProfiles,
  playthings,
  enrichment,
  progression,
  labels,
  events = [],
  achievementFlags = 0,
  online = false,
  busy = false,
  seenSnapshot = "",
  atlasQuery = "",
  selected = -1,
  selectedBenthic = -1,
  cardNo = 0,
  pose = 3,
  category = 0,
  map = -1,
  lastView = "",
  noticeTimer,
  refreshTimer,
  reading = false;
const memory = {};
const collectionSelection = new Map();
const expandedHabitats = new Set();
const collectionFilters = { species: 255, rarity: 255, favorites: false, shiny: false };
const collectionPageSize = 20;
let collectionOffset = 0, collectionData, collectionRequest, collectionError;
let clockState, clockSetup = false;
const traits = ["", "领游", "大胆", "合群", "好奇"];
const decorCatalog = window.PoolDecor.items.map(([name,position,origin,,cost,warmth,comfort,quiet]) => {
  const signed = (value) => value >= 0 ? "+" + value : String(value);
  return [name, "水温 " + signed(warmth) + "°C · 舒适 " + signed(comfort) + " · 宁静 " + signed(quiet), 3*cost, position, origin];
});
const suiteWeights = window.PoolDecor.weights;
const installedSuiteCount = (origin) =>
  [tank[16],tank[17],tank[18]].filter((item) => decorCatalog[item][4] === origin).length;
const decorPositions = ["底材", "礁石", "海草"];
const equipmentSlots = [0,1,2,0,1,2,3,4];
const equipmentPower = [2,2,1,1,1,2,2,1];
const equipmentEffect = (id) => progression?.length>=100 && id===6
  ? "每 15 分钟检查一次饥饿状态。有鱼饱食度低于 70，且水中没有余饵时投 1 粒。" : C.shopEffects[id];
const operatingPower = (id) => {
  const position = [0, 1, 3].indexOf(id);
  return Math.max(1, equipmentPower[id] + (position < 0 ? 0 : (s[201 + position] >> 3) - 1));
};
const slotNames = ["照明", "水流", "植被", "投喂", "探测"];
const tankOp = {mark:32,assign:33,release:34,rule:35,research:36,speech:37,buy:38,place:39,equipment:40,preset:41,discard:42,capacity:43,favorite:44,buyFertilizer:45,useFertilizer:46,withdraw:47,plaything:48,relic:49,filter:50,exchange:51,speechPack:52,benthic:53};
const bedSpecies = [
  {name:"缓存礁蟹", hint:"首访校准后，会从礁石边到访。", habit:"沿海床横行，受惊时回礁石边躲藏。吃沉到底部的鱼食。"},
  {name:"页纹蜗牛", hint:"首访校准后，藻床茂盛时会到访。", habit:"缓慢爬向藻床，饥饿时啃食藻叶。沉底鱼食能增加亲密度。"},
];
const habitatActions=["","寻找温暖水域","寻找凉水","寻找光照","寻入草荫","躲进岩影","寻找低光区","寻找合适的水流","寻找安静水域","寻找舒适的环境","回到偏好的水层"];
const playCatalog = [
  ["悬浮皮球","选择悬浮深度。鱼撞上后，球会弹开，再慢慢浮回原来的水层。"],
  ["缸底留声机","唱盘转动，每隔一小段时间播放三音短曲。使用设备的音效与音量设置。"],
  ["气泡塔","从海床持续升起一列小气泡。"],
];
const fertilizerPrice = 12, fertilizerLimit = 12;
const relicCatalog = [
  ["荧光二进制海藻","绿色与青色的 0 和 1 沿草茎生长。水流带动枝叶，叶尖有微小气泡。"],
  ["光纤珊瑚簇","枝条将光点送到末端。受惊的小型胆怯鱼会游入珊瑚附近避险。"],
  ["重力反转水母伞","倒挂在水面下的丝带随波漂浮，浅水鱼会穿行，丝带受撞击而弯曲。"],
  ["遗忘软盘残骸","海床一角的复古磁碟。好奇的鱼会悬停扫描，偶尔吐出问号或十六进制气泡。"],
  ["全息微缩灯塔","每十秒扫过一道微光。照到字符或轮廓鱼时，露出内部骨骼像素。"],
  ["亚特兰蒂斯废墟","带有断柱、沉门和余光的海床遗迹。"],
  ["语料包 · 赛博禅意与虚无","新增关于时间、记忆和数字存在的七句鱼语。"],
  ["语料包 · 深夜打工人电台","新增七句夜间陪伴鱼语。本地时间 22:00 至次日 04:00 更常出现。"],
];
const filterNames=["原色","CRT 监视器扫描线","绿色矢量显示器","复古黑白","墨绿色显像"];
const speechPacks=[
  ["栖地手记","鱼留意水层、草尖、礁石和灯影的十二句短语。"],
  ["旧网考古","从软盘、芯片和观测日志里翻出的十二段旧事。"],
  ["同行鱼群","鱼与鱼之间的十二句问候、陪伴和玩笑。"],
  ["观测站异常广播","来自值班日志、尾鳍补丁和气泡预算的十二句幽默播报。"],
];
const growthResearch = [
  ["常驻扩列 I","注册席由三席增到四席。",-1,9],
  ["来访扩窗 I","同时来访由一席增到两席。",0,9],
  ["常驻扩列 II","注册席由四席增到五席。",1,9],
  ["来访扩窗 II","同时来访由两席增到三席。",2,9],
  ["发光孢子培养","健康海草的叶尖会散出发光孢子。",-1,10],
  ["外部样本中继","授权一条未标星、非闪光的 N 鱼等待交换。飞船送回 SR 或 UR，原鱼收入收藏仓。",3,11],
];
function remember(key, val) {
  try {
    if (val === null) localStorage.removeItem("pool." + key);
    else localStorage.setItem("pool." + key, val);
  } catch {}
  memory[key] = val;
}
function recall(key) {
  try {
    return localStorage.getItem("pool." + key) ?? memory[key];
  } catch {
    return memory[key];
  }
}
let token = "";
let openingSession, pending;
try { token = sessionStorage.getItem("pool.session") || ""; } catch {}
remember("token", null);
try {
  pending = JSON.parse(recall("pending") || "null");
} catch {
  pending = null;
}
function hex(bytes) {
  return Array.from(bytes, (n) => n.toString(16).padStart(2, "0")).join("");
}
function random(n) {
  return hex(crypto.getRandomValues(new Uint8Array(n)));
}
function bytes(raw, len) {
  if (typeof raw !== "string" || raw.length !== 2 * len || !/^[\da-f]+$/i.test(raw))
    throw Error("状态数据不完整");
  return Uint8Array.from(raw.match(/../g), (c) => parseInt(c, 16));
}
const le16 = (a, i) => a[i] + 256 * a[i + 1],
  le32 = (a, i) => le16(a, i) + 65536 * le16(a, i + 2);
const idBytes = (id) => [id & 255, (id >>> 8) & 255, (id >>> 16) & 255, id >>> 24];
const connected = () => online && !busy && !pending;
const has = (a, bit) => !!(a & (1 << bit));
const money = () => le32(s, 0),
  tech = () => le16(s, 4),
  region = () => s[10],
  known = (id) => has(id < 16 ? le16(s, 8) : le16(s, 195), id % 16),
  progress = (id) => s[id < 12 ? 76 + id : id < 16 ? 143 + id - 12 : 159 + id - 16],
  full = () => C.names.filter((_, id) => progress(id) === 100).length;
const cardKnown = (id, n) => has(d[282 + Math.floor((id * 6 + n) / 8)], (id * 6 + n) % 8);
function put(parent, tag, label, css) {
  let node = document.createElement(tag);
  if (label != null) node.textContent = label;
  if (css) node.className = css;
  parent.append(node);
  return node;
}
function btn(parent, label, fn, disabled = false) {
  let b = put(parent, "button", label);
  b.type = "button";
  b.disabled = disabled;
  b.onclick = fn;
  return b;
}
function action(parent, label, op, data, allowed = true) {
  let b = btn(
    parent,
    label,
    () => command(op, typeof data === "function" ? data() : data).catch((e) => notice(e.message)),
    !allowed || !online || busy || !!pending,
  );
  b.dataset.op = String(op);
  if (Array.isArray(data)) b.dataset.payload = data.join(",");
  return b;
}
function title(name, en) {
  put(host, "p", en, "kicker");
  put(host, "h2", name);
}
function section(name) {
  put(host, "h3", name, "section-title");
  return put(host, "div", null, "grid");
}
function tile(parent, name, note, meta) {
  let box = put(parent, "article", null, "card");
  if (meta) put(box, "div", meta, "meta");
  put(box, "h3", name);
  if (note) put(box, "p", note);
  return box;
}
function tabs(parent, labels, idx, change) {
  let box = put(parent, "div", null, "tabs");
  labels.forEach((label, i) =>
    btn(box, label, () => change(i)).setAttribute("aria-current", String(idx === i)),
  );
  return box;
}
function select(parent, label, options, current) {
  const wrapper = put(parent, "label", label),
    inp = put(wrapper, "select");
  options.forEach((v, i) => {
    let value = Array.isArray(v) ? v[0] : i,
      text = Array.isArray(v) ? v[1] : v;
    let o = put(inp, "option", text);
    o.value = value;
  });
  inp.value = String(current);
  return inp;
}
function notice(text) {
  $("notice").textContent = text;
  clearTimeout(noticeTimer);
  if (text) noticeTimer = setTimeout(() => ($("notice").textContent = ""), 8000);
}
function link(ok, text) {
  online = ok;
  $("lamp").classList.toggle("on", ok);
  $("link").textContent = text;
}
async function api(path, body, audio = false) {
  const controller = new AbortController(),
    timeout = setTimeout(() => controller.abort(), 9000);
  try {
    let res = await fetch("api/" + path, {
      method: body ? "POST" : "GET",
      headers: body ? { "Content-Type": "application/json" } : {},
      body: body ? JSON.stringify(body) : undefined,
      cache: "no-store",
      signal: controller.signal,
    });
    if (!res.ok) {
      let e = Error(
        {
          401: "设备会话已到期，正在重新连接",
          403: "设备拒绝请求，请确认访问的是棱镜显示的本地地址",
          409: "设备暂忙，请重试",
          429: "操作过于频繁，请稍后再试",
          503: "设备暂时无法保存，请稍后重试",
        }[res.status] || "设备返回错误 " + res.status,
      );
      e.status = res.status;
      throw e;
    }
    if (audio) {
      if (!res.headers.get("Content-Type")?.startsWith("audio/wav")) throw Error("设备没有返回 WAV 录音");
      return await res.arrayBuffer();
    }
    return await res.json();
  } catch (e) {
    if (e.name === "AbortError" || e instanceof TypeError)
      throw Error("设备未响应，请检查是否仍在同一 Wi-Fi");
    throw e;
  } finally {
    clearTimeout(timeout);
  }
}
async function session() {
  if (token) return token;
  if (!openingSession) {
    openingSession = api("session", {}).then(reply => {
      if (!reply.ok || !/^[0-9a-f]{32}$/.test(reply.token)) throw Error("设备未能建立会话");
      token = reply.token;
      try { sessionStorage.setItem("pool.session", token); } catch {}
      return token;
    }).finally(() => { openingSession = null; });
  }
  return openingSession;
}
async function station(path, data = {}, audio = false) {
  const previous = await session();
  try {
    return await api(path, {...data, token: previous}, audio);
  } catch (e) {
    if (e.status !== 401) throw e;
    if (token === previous) {
      token = "";
      try { sessionStorage.removeItem("pool.session"); } catch {}
    }
    return api(path, {...data, token: await session()}, audio);
  }
}
async function poll(force = false) {
  if (reading) return;
  reading = true;
  clearTimeout(refreshTimer);
  try {
    let v = await station("state", page === "layout" ? {enrichment:true} : {});
    let next = bytes(v.base, 231),
      detail = bytes(v.detail, 405);
    const nextTank = v.tank && v.tank.startsWith("02") ? bytes(v.tank, 316) : null;
    let previous = online;
    link(true, "已连接 · " + (nextTank ? "赛博鱼缸" : C.zones[next[10]]));
    if (Number.isInteger(v.labelRevision) && labels?.revision !== v.labelRevision) {
      try { labels = await station("labels", {action:"status"}); } catch {}
    }
    const snapshot = v.base + v.detail + (v.tank || "") + (v.benthic || "") +
      (v.habitatProfiles || "") + (v.achievements || 0) + (v.play || "") +
      (v.enrichment || "") + (v.progression || "") + (labels?.revision || 0) + JSON.stringify(v.events);
    let changed = seenSnapshot !== snapshot;
    seenSnapshot = snapshot;
    const archiveChanged = !!nextTank && (!tank || le32(tank,26) !== le32(nextTank,26));
    s = next;
    d = detail;
    tank = nextTank;
    benthic = v.benthic ? bytes(v.benthic,26) : null;
    habitatProfiles = v.habitatProfiles ? bytes(v.habitatProfiles,64) : null;
    playthings = v.play ? bytes(v.play,6) : null;
    progression = v.progression ? bytes(v.progression,v.progression.length===200?100:77) : null;
    if (v.enrichment) enrichment = bytes(v.enrichment,v.enrichment.length/2);
    events = (v.events || []).map((e) => bytes(e, 12));
    achievementFlags = v.achievements || 0;
    clockState = v.clock;
    if (clockState && !clockState.configured && !clockSetup) {
      clockSetup = true;
      syncStationClock("setup").catch(() => {});
    }
    showStationTime();
    if (force || !previous || !lastView ||
        (page === "collection" && archiveChanged && host.dataset.draft !== "yes") ||
        (changed && livePage())) render();
  } catch (e) {
    let previouslyOnline = online;
    link(false, "连接中断 · 自动重连中");
    if (previouslyOnline || !lastView) render();
  } finally {
    reading = false;
    refreshTimer = setTimeout(() => poll(), document.hidden ? 7000 : 2500);
  }
}
function livePage() {
  return (
    !["settings", "conch", "collection"].includes(page) &&
    host.dataset.draft !== "yes" &&
    !(page === "atlas" && (selected >= 0 || selectedBenthic >= 0)) &&
    !document.activeElement?.matches("input,select,textarea")
  );
}
async function transaction(record) {
  let r = await station("command", record);
  if (r.id !== record.id) throw Error("回执未匹配，请重试同一操作");
  pending = null;
  remember("pending", null);
  if (!r.ok) throw Error("设备未接受操作，请检查库存、前置条件和样本");
}
async function command(op, arr) {
  if (!online || busy || pending) throw Error("当前不能提交，请先恢复连接或确认待处理操作");
  if (!Array.isArray(arr) || arr.some((n) => !Number.isInteger(n))) throw Error("操作参数无效");
  pending = { id: random(4), op, payload: hex(Uint8Array.from(arr)) };
  remember("pending", JSON.stringify(pending));
  return deliver();
}
async function deliver() {
  if (!pending || busy) return;
  busy = true;
  render();
  try {
    await transaction(pending);
    notice("设备已执行");
  } finally {
    busy = false;
    delete host.dataset.draft;
    await poll(true);
    render();
  }
}
host.addEventListener("change", (e) => {
  if ((page === "layout" || e.target.matches("[data-draft]")) && e.target.tagName === "SELECT") host.dataset.draft = "yes";
});
function navigate(to) {
  delete host.dataset.draft;
  if (page === "conch" && to !== "conch") window.PoolConch?.unmount?.();
  if (to === "collection" && page !== to) {
    collectionData = null;
    collectionError = null;
  }
  page = to;
  lastView = "";
  render();
  if (to === "layout" && online) poll(true);
  window.scrollTo(0, 0);
}

function render() {
  for (const b of document.querySelectorAll("nav button"))
    b.setAttribute("aria-current", String(navGroups[b.dataset.nav][1].includes(page)));
  if (page === "conch" && lastView === page && s) return;
  host.replaceChildren();
  lastView = page;
  if (!s) {
    put(host, "p", "请确认观测站已打开，手机或电脑与设备连接同一 Wi-Fi。恢复连接后会自动读取存档。");
    return;
  }
  if (!online) {
    put(host, "p", "显示最近一次读取的数据 · 恢复 Wi-Fi 后可操作");
  }
  if (pending) {
    const b = tile(host, "有一项操作等待确认", "重试会沿用同一流水号。");
    btn(b, "确认待处理操作", () => deliver().catch((e) => notice(e.message)), !online || busy);
  }
  subnav();
  const views = {
    overview,
    atlas,
    tech: research,
    tree: techTree,
    store: () => market(false),
    warehouse: () => market(true),
    collection,
    presets: tankPresets,
    layout,
    journal,
    achievements,
    settings,
    conch,
  };
  views[page]();
}
function conch() {
  put(host, "h2", "神奇海螺");
  if (window.PoolConch)
    window.PoolConch.mount(host, {
      online: () => online,
      xiaozhi: (action) => station("xiaozhi", { action }),
      wake: (action, enabled) => station("wake", { action, enabled }),
      microphone: (action) => station("microphone", { action }, action === "audio"),
    });
  else put(host, "p", "海螺组件未能载入，请刷新页面。");
}
const stationChapters=[
  ["零号页 · 遗落的微光","阵列停止运转前的最后一瞬，有人把一份未释放的内存镜像留在了深处。探针接通时，漆黑的 address 空间里正有几串微光在缓慢摆动——最亮的那尾总喜欢在水面边缘折返，另一尾则会先收起伞盖再轻轻上浮。日志还空着，先安静地看它们游一会儿吧。",()=>true],
  ["第一次回执 · 012 号访客","你记下了它们折返与呼吸的节拍，并试着向水里投下第一粒数据微光。黑暗的边界回了一串没有校验码的波纹，紧接着，一条从未见过的访客顺着水流游了进来。它没有急着离开，只是停在光点旁，像是在确认这片深海终于有了新的注视者。",()=>known(11)],
  ["八份证词 · 栖地苏醒","观测记录里已经攒下了八种截然不同的游动姿态。旧时代的维修日志曾以为栖地只是一组冰冷的流体参数，如今水底却摇曳起发光的数据水草。鱼群开始自己挑选喜欢的水层、微光与藏身处——如果你愿意，也可以去补给站挑几样小物件，替它们布置这片角落。",()=>progression[7]>=8],
  ["全频段 · 留下的名字","观测视野终于完全敞开。现在，你可以留住五位熟悉的老朋友在这里慢慢长大，也为偶尔路过的陌生访客留出三扇窗。最初的档案里只有一串冰冷的十六进制编号，而如今，有些鱼已经有了属于自己的名字。",()=>progression[1]===5 && progression[2]===3],
  ["边缘重构 · 显影的轮廓","探针的光学算法越过了字符的迷雾。那些曾经在黑暗里摆动的符号开始向内坍缩，勾勒出纤细的发光线框。你第一次看清了水母伞盖边缘的微光脉冲，也看清了灯鱼尾鳍摆动时划出的弧线——它们不再只是一串数据，而是有了自己的形状。",()=>has(tech(),1),true],
  ["深层奇点 · 意外的潮汐","水面突然毫无征兆地泛起一圈金色波纹，连最活跃的小鱼也停在原地安静下来。一尾从未出现在常规索引里的奇点生物，正拖曳着细碎的光尘缓缓穿过视野。在长达百年的内存漂移里，总有一些被遗忘的旧梦，会在某个不经意的午后游到你面前。",()=>C.rarities.some((rarity,id)=>rarity>=2 && known(id)),true],
  ["频段跃迁 · 另一片深海","调谐旋钮拨向了更深处的扇区。水体变得沉静而幽蓝，阻力也比浅滩更厚重一些。在这里，鱼群的游动不再那么急促，它们习惯贴着水底的微光缓缓巡游，像一群在休眠服务器深处守夜的幽灵。不同的内存分区，原来藏着截然不同的脾气。",()=>has(achievementFlags,21),true],
  ["全息重逢 · 跨越纪元的凝视","所有的线框终于被填满了色彩与温度。鲜活的像素生命在透明棱镜里自由穿梭，仿佛有一片微缩的未来海洋正悬浮在你的书桌之上。旧时代工程师留下的最后一行注释在此刻亮起：“如果五百年后还有人愿意点亮这盏微光，就把这片海交给他吧。”",()=>has(tech(),2),true],
  ["零点静默 · 守夜人协议","指针越过午夜，探针自动调暗了棱镜里的微光。大部分鱼群已经沉入水草丛中进入低功耗休眠，只有几只夜行生物还在缓慢地吐着气泡。散热风扇的声音很轻，整片内存池都在陪你一起安静地度过这个夜晚。",()=>has(achievementFlags,22),true],
  ["彼岸频率 · 海螺的回响","沉睡在海床中央的螺旋贝壳第一次亮起了呼吸灯。它在这里躺了几个世纪，收集着所有路过鱼群的梦境与低语。如今，随着外部频段的打通，当你向它低语时，整片水域的鱼群都会停下脚步，倾听来自另一个时代的声音。",()=>has(achievementFlags,23),true],
  ["外部读写 · 水之外的信号","深夜收到一份未知来源的观测回执。它请求借阅一条普通鱼，承诺将原记录完整存档，并发回一份从未见过的样本。中继可以收信了。只有你授权的那条鱼会进入交换序列。",()=>has(progression[0],5)],
  ["返航 · 来自另一片水","光束熄灭后，回来的鱼鳍在水面下发亮。原来的那条鱼还在收藏仓，它的名字也在。交接日志留下了一行很短的文字：谢谢你告诉我们，怎样给一条鱼留位置。",()=>has(achievementFlags,20)],
  ["开放结局 · 下一位观测员","二十八个物种的索引都已填满。观测站把这一轮日志签在你的名下，又在最后面留了一张空白页。水面还会自己起波纹。下一次有人打开这份镜像时，会先看见你喜欢的那片水。",()=>progression[7]===C.names.length],
];
function storyCard(parent,archive=false){
  const available=stationChapters.filter(([, ,unlocked])=>unlocked());
  if(!archive){
    const [title,text]=available.filter(([, , ,sideStory])=>!sideStory).at(-1);
    const card=tile(parent,title,text,"观测站档案");
    btn(card,"查看已解锁章节",()=>navigate("journal"));
    return;
  }
  const shelf=section("观测站档案");
  for(const [title,text] of available)tile(shelf,title,text);
}
function overview() {
  put(host, "h2", tank ? labels?.tank || "赛博鱼缸" : C.zones[region()]);
  let deck = put(host, "div", null, "deck");
  viewModes(deck);
  const hero = tile(deck, "水面照料", null, null);
  hero.classList.add("hero");
  if(progression)storyCard(host);
  if (tank && labels) btn(hero, "给鱼缸命名", () => editLabel("tank",null,labels.tank), !connected());
  let tags = put(hero, "div", null, "tags");
  [
    money() + " 份样本",
    tank ? tankFish(0, 5).length + " / "+(progression?.[1] || 5)+" 条注册鱼 · " +
      tankFish(5, 3).length + " / "+(progression?.[2] || 3)+" 条访客" : s[11] + " 尾在场",
    C.names.filter((_, i) => known(i)).length + " / " + C.names.length + " 种已发现",
  ].forEach((t) => put(tags, "span", t, "tag"));
  const feed = put(hero, "p", null, "feed-selection");
  const foodColor = put(feed, "span", null, "feed-swatch");
  foodColor.dataset.food = s[138];
  foodColor.setAttribute("aria-hidden", "true");
  put(feed, "span", "选用 " + C.foodNames[s[138]] + " · 剩余 " + s[139 + s[138]] + " 粒");
  const acts = put(hero, "div", null, "actions");
  action(acts, "向水面中央投喂", 2, [160, 0, 4], s[139 + s[138]] > 0).className = "primary";
  if(progression && le32(progression,10)){
    put(hero,"p","已授权一条普通鱼，等待低频飞船偶遇。");
    action(acts,"撤回交换授权",tankOp.exchange,idBytes(0));
  }
  if (!known(11)) {
    const guide = [
      "观察布尔灯鱼游到浅滩边缘时折返，再留意堆栈水母收伞后短暂停留。设备会自动记下这两个动作，先后顺序不限。",
      "已记录布尔灯鱼的浅水折返。接着留意堆栈水母收伞后的短暂停留。",
      "已记录堆栈水母的收伞。接着留意布尔灯鱼游到浅滩边缘时的折返。",
      "两个动作都已记录。点「校准浅滩频段」，即可免费引来首位访客。",
    ];
    put(hero, "p", s[97] & 4 ? "浅滩频段已校准。留意水域边缘：首位访客正在入场。" : guide[s[97] & 3]);
    if (s[97] === 3) action(acts, "校准浅滩频段", 6, []);
  } else {
    action(
      acts,
      s[126] ? "访客已登记" : "邀请访客 · 4 样本",
      7,
      () => Array.from(crypto.getRandomValues(new Uint8Array(4))),
      !s[126] && money() >= 4,
    );
  }
  if (tank) {
    if(progression){
      put(host,"p","注册席 "+progression[1]+"/5 · 访客席 "+progression[2]+"/3 · 产出 "+(le16(progression,8)/100).toFixed(2)+" 样本／分钟");
      if(progression.length>=100)put(host,"small","在线与离线每 15 分钟减少 1 点饱食度。");
    }
    const residents = section("注册鱼席位");
    const fullStore = le16(tank, 21) >= le16(tank, 19);
    for (const {slot, fish} of residentSeats()) {
      const seatName = "第 " + (slot + 1) + " 席";
      if (!fish) {
        const card = tile(residents, "空席", "可从收藏仓库手动选鱼入缸。", seatName);
        card.dataset.emptySeat = slot;
        btn(card, "前往收藏", () => navigate("collection"));
        continue;
      }
      const card = tankFishCard(residents, fish, "注册鱼 · " + (slot + 1));
      const controls = put(card, "div", null, "actions");
      const swap = btn(controls, "替换这条鱼", () => openResidentSwap(fish), !connected());
      swap.dataset.swap = slot;
      action(controls, "撤下", tankOp.withdraw, [slot, ...idBytes(fish.id)], !fullStore);
      if (fullStore) put(card, "small", "收藏仓库已满，腾出空间后可撤下。");
      if(progression && has(progression[0],5)){
        const armed=le32(progression,10)===fish.id;
        if(armed || (!fish.favorite && !fish.shiny && C.rarities[fish.species]===0)){
          btn(controls,armed?"取消飞船交换":"授权飞船交换",()=>{
            if(!armed && !confirm("飞船偶遇将原鱼收入收藏仓，并送回一条 SR 或 UR 鱼。授权这条鱼吗？"))return;
            command(tankOp.exchange,idBytes(armed?0:fish.id)).catch(e=>notice(e.message));
          },!connected() || (!armed && fullStore));
        }
      }
    }
    const guests = section("临时来访");
    const visitors = tankFish(5, 3);
    if (!visitors.length) put(guests, "p", "鱼缸可同时容纳 " + (progression?.[2] || 3) + " 条访客。");
    if(fullStore){
      const full = tile(guests, "收藏仓库已满", "可以请访客离开，或到商店扩容。");
      btn(full, "查阅仓库扩容", () => { category = 0; navigate("store"); });
    }
    for (const fish of visitors) {
      const status = fish.flags & 2 ? "正在离开" : !(fish.flags & 1) ? "正在入缸" : fish.flags & 4 ? "愿意留下" : "等待进食";
      const box = tankFishCard(guests, fish, status);
      if (fish.flags & 4) action(box, fullStore ? "收藏仓库已满" : "标记并收藏", tankOp.mark, idBytes(fish.id), !fullStore);
      if ((fish.flags & 3) === 1) action(box, "请访客离开", tankOp.discard, idBytes(fish.id));
    }
    if(benthic)showBenthic(section("底栖生物"));
  } else {
  const fish = section("本池个体");
  for (let k = 0; k < s[11]; k++) individual(fish, k);
  let ptr = [];
  for (let k = 10; k < 22; k++) if (le32(d, k * 8)) ptr.push(k);
  if (ptr.length) {
    const pointers = section("记忆指针");
    ptr.forEach((k) => individual(pointers, k));
  }
  }
  if (has(tech(), 4)) {
    let b = tile(host, "频段信标", "频段会改变匹配鱼种的来访权重。");
    let slots = [beaconOption(b, "主频", s[14])];
    if (has(tech(), 5)) slots.push(beaconOption(b, "副频", s[15]));
    action(b, "应用频段", 4, () => [
      tech() & 255,
      tech() >> 8,
      0,
      0,
      +slots[0].value,
      slots[1] ? +slots[1].value : s[15],
    ]);
  }
}
function beaconOption(parent, field, value) {
  const input = select(parent, field, C.beacons, value);
  input.dataset.draft = "yes";
  const help = put(parent, "p", null, "beacon-hint");
  help.setAttribute("aria-live", "polite");
  function update() {
    const channel = +input.value;
    if (!channel) {
      help.textContent = "空槽不会改变鱼类的来访权重。";
      return;
    }
    const examples = C.names.filter((_, id) =>
      (tank || C.regions[id] === region()) &&
      (channel === 4 ? C.rarities[id] === 3 : C.affinities[id] === channel)
    );
    const group = channel === 4 ? "最高稀有度（UR）鱼种" : C.beacons[channel] + "偏好的鱼种";
    help.textContent = "更容易遇到" + group + (examples.length ? "，例如 " + examples.slice(0, 4).join("、") + "。" : "。") +
      (channel === 3 ? " 普通鱼的来访权重也会降低。" : "");
  }
  input.addEventListener("change", update);
  update();
  return input;
}
function readTankFish(buffer, offset, slot) {
  const id = le32(buffer, offset);
  return id ? {
    id, slot, species: buffer[offset + 4], variant: buffer[offset + 5] & 3,
    shiny: !!(buffer[offset + 5] & 4), growth: buffer[offset + 6], satiety: buffer[offset + 7],
    trust: buffer[offset + 8], trait: buffer[offset + 9], flags: buffer[offset + 10],
    favorite: !!(buffer[offset + 10] & 8),
    nature: Array.from(buffer.slice(offset + 11, offset + 15)),
    fit: buffer[offset + 15], temperature: buffer[offset + 16], comfort: buffer[offset + 17], quiet: buffer[offset + 18],
  } : null;
}
function tankFish(first, count) {
  const found = [];
  for (let slot = first; slot < first + count; ++slot) {
    const entry = readTankFish(tank, 32 + slot * 19, slot);
    if (entry) found.push(entry);
  }
  return found;
}
function residentSeats() {
  return Array.from({length:progression?.[1] || 5}, (_, slot) => ({
    slot, fish: readTankFish(tank, 32 + slot * 19, slot),
  }));
}
function assignResident(slot, entry, occupant) {
  return command(tankOp.assign, [slot, ...idBytes(entry.id), ...idBytes(occupant?.id || 0)]);
}
const fishName = (fish) => labels?.fish?.[fish.id] || C.names[fish.species];
function editLabel(kind,id,initial) {
  const dialog = put(document.body,"dialog",null,"swap-fish-dialog");
  const title = {tank:"鱼缸名称",fish:"个体名称",preset:"预设名称"}[kind];
  put(dialog,"h2",title);
  const field=put(dialog,"label",title);
  const name=put(field,"input");
  name.value=initial || "";
  name.maxLength=36;
  put(dialog,"small","留空可恢复默认名称。");
  const status=put(dialog,"p",null,"meta");
  status.setAttribute("role","status");
  const buttons=put(dialog,"div",null,"actions");
  let saving=false;
  const submit=btn(buttons,"保存",async()=>{
    if(saving)return;
    const value=name.value.trim();
    if(new TextEncoder().encode(value).length>36){
      status.textContent="名称最多可输入 12 个常见汉字。";
      return;
    }
    saving=true;
    submit.disabled=true;
    status.textContent="正在保存…";
    try{
      labels=await station("labels",{action:"set",kind,id,name:value});
      dialog.close();
      render();
    }catch(error){
      status.textContent=error.message;
    }finally{
      saving=false;
      submit.disabled=false;
    }
  });
  btn(buttons,"取消",()=>dialog.close());
  name.addEventListener("keydown",(event)=>{if(event.key==="Enter"&&!event.isComposing)submit.click();});
  dialog.addEventListener("close",()=>dialog.remove(),{once:true});
  dialog.showModal();
  name.focus();
}
function tankFishCard(parent, fish, status) {
  const species=C.names[fish.species];
  const name=fishName(fish);
  const card = tile(parent, name, name===species ? null : species, status + " · #" + fish.id);
  const badges = [C.ranks[C.rarities[fish.species]], C.variantNames[fish.variant]];
  if (fish.favorite) badges.push("★ 星标");
  if (fish.shiny) badges.push("闪光");
  if (fish.trait) badges.push(traits[fish.trait]);
  if (fish.flags & 16) badges.push("随声律动");
  put(card, "p", badges.join(" · "));
  put(card, "p", "成长 " + fish.growth + "% · 饱食 " + fish.satiety + " · 亲密 " + fish.trust);
  put(card, "small", ["活跃", "胆量", "社交", "好奇"].map((label, i) => label + " " + fish.nature[i]).join(" · "));
  if (fish.slot < 8 && fish.flags & 1) {
    put(card, "p", fish.temperature + "°C · 舒适 " + fish.comfort + " · 宁静 " + fish.quiet + " · 偏好 " + fish.fit, "small");
    if(habitatProfiles) {
      const [low,high,light,flow,quiet,comfort,current,activity]=habitatProfiles.subarray(8*fish.slot,8*fish.slot+8);
      const details=put(card,"details",null,"fish-preference");
      details.open=expandedHabitats.has(fish.id);
      details.addEventListener("toggle",()=>{
        if(!details.isConnected)return;
        if(details.open)expandedHabitats.add(fish.id);else expandedHabitats.delete(fish.id);
      });
      put(details,"summary",habitatActions[activity] || "栖地偏好");
      put(details,"p","偏好 "+low+"–"+high+"°C · 光照 "+light+"/4 · 水流 "+flow+"/100");
      put(details,"p","宁静至少 "+quiet+" · 舒适至少 "+comfort+" · 当前水流 "+current);
    }
  }
  if(progression && fish.slot<5)put(card,"small","基础产出 "+(progression[57+C.rarities[fish.species]]/100).toFixed(2)+" 样本／分钟");
  if(labels && (fish.slot<5 || fish.slot===8))
    btn(card,"命名",()=>editLabel("fish",fish.id,labels.fish?.[fish.id]),!connected());
  return card;
}
function benthicArt(parent,type,mode,name){
  const image=put(parent,"img",null,"benthic-art");
  image.src="benthic-"+type+"-"+mode+".png";
  image.alt=name;
}
function showBenthic(parent){
  bedSpecies.forEach(({name,hint},type)=>{
    const offset=2+12*type, id=le32(benthic,offset);
    const [state,growth,fullness,trust,meals,behavior,ready,seconds]=benthic.subarray(offset+4,offset+12);
    const custom=id && labels?.fish?.[id];
    const title=custom || name;
    const box=tile(parent,title,id ? custom ? name : null : hint,
      !id?"空席":state===2?"独立底栖席 · #"+id:ready?"愿意留下 · #"+id:"来访中 · #"+id);
    box.dataset.benthic=type;
    if(!id)return;
    benthicArt(box,type,3,name);
    put(box,"p",["歇息","沿底移动","吃食","正在啃藻","躲向礁石"][behavior]+(state===1?" · 剩余 "+seconds+" 秒":""));
    put(box,"p","成长 "+growth+"% · 饱食 "+fullness+" · 亲密 "+trust+" · 进食 "+meals+" 次","small");
    const controls=put(box,"div",null,"actions");
    const payload=[type,0,...idBytes(id)];
    action(controls,"投放沉底饲料",tankOp.benthic,payload,fullness<88 && s[139+s[138]]>0);
    if(state===1)action(controls,"收养到底栖席",tankOp.benthic,[type,1,...idBytes(id)],!!ready);
    else if(labels)btn(controls,"命名",()=>editLabel("fish",id,custom),!connected());
    btn(controls,state===1?"请离":"放生",()=>{
      if(state===2 && !confirm("放生「"+title+"」？图鉴记录会保留。"))return;
      command(tankOp.benthic,[type,2,...idBytes(id)]).catch(error=>notice(error.message));
    },!connected());
  });
}
function collectionKey() {
  return tank && [le32(tank, 26), collectionOffset, ...Object.values(collectionFilters)].join("/");
}
function decodeCollectionPage(reply) {
  const data = bytes(reply.page, 422), total = le16(data, 0), fish = [];
  for (let i = 0; i < collectionPageSize; i++) {
    const offset = 2 + i * 21;
    const entry = readTankFish(data, offset + 2, 8);
    if (entry) fish.push({...entry, index:le16(data, offset)});
  }
  return {total, fish};
}

function openResidentSwap(resident) {
  const dialog = put(document.body, "dialog", null, "swap-fish-dialog");
  put(dialog, "h2", "替换第 " + (resident.slot + 1) + " 席");
  put(dialog, "p", "现在是 " + fishName(resident) + "，换出后会回到收藏仓库。");
  const filter = put(dialog, "div", null, "collection-toolbar");
  const species = select(filter, "鱼种", [[255, "全部"], ...C.names.map((name, id) => [id, name])], 255);
  const starRow = put(filter, "label", null, "check-row");
  const starred = put(starRow, "input");
  starred.type = "checkbox";
  put(starRow, "span", "仅星标");
  btn(filter, "关闭", () => dialog.close());
  const list = put(dialog, "div", null, "swap-fish-list");
  list.setAttribute("aria-live", "polite");
  dialog.addEventListener("close", () => dialog.remove(), {once:true});
  dialog.showModal();
  let offset = 0, generation = 0, swapping = false;
  async function load() {
    const ticket = ++generation;
    list.replaceChildren();
    put(list, "p", "正在读取收藏…");
    try {
      const reply = await station("collection", {offset, species:+species.value, rarity:255, filters:starred.checked ? 1 : 0});
      if (!dialog.open || ticket !== generation) return;
      const {total, fish} = decodeCollectionPage(reply);
      list.replaceChildren();
      if (!total) {
        put(list, "p", "没有可选的收藏鱼。");
        return;
      }
      for (const entry of fish) {
        const active = tankFish(5, 3).some((f) => f.id === entry.id);
        const card = tile(list, fishName(entry), [
          entry.favorite ? "★" : "", C.ranks[C.rarities[entry.species]],
          C.variantNames[entry.variant], entry.shiny ? "闪光" : "",
          "成长 " + entry.growth + "%", "#" + entry.id,
        ].filter(Boolean).join(" · "));
        btn(card, active ? "正在移入仓库" : "换入此席", async () => {
          if (swapping) return;
          swapping = true;
          try {
            if (tankFish(resident.slot, 1)[0]?.id !== resident.id) throw Error("该席位已更新，请关闭后重新选择。");
            await assignResident(resident.slot, entry, resident);
            if (dialog.open) dialog.close();
          } catch (error) {
            if (dialog.open) put(list, "p", error.message, "meta");
          } finally {
            swapping = false;
          }
        }, active || !connected());
      }
      if (total > collectionPageSize) {
        const pager = put(list, "div", null, "collection-toolbar");
        btn(pager, "上一页", () => { offset -= collectionPageSize; load(); }, !offset);
        put(pager, "span", (offset / collectionPageSize + 1) + " / " + Math.ceil(total / collectionPageSize));
        btn(pager, "下一页", () => { offset += collectionPageSize; load(); }, offset + collectionPageSize >= total);
      }
    } catch (error) {
      if (!dialog.open || ticket !== generation) return;
      list.replaceChildren();
      put(list, "p", error.message);
      btn(list, "重新读取", load);
    }
  }
  function refilter() { offset = 0; load(); }
  species.addEventListener("change", refilter);
  starred.addEventListener("change", refilter);
  load();
}

function requestCollection(key) {
  if (!online || collectionRequest === key || collectionError?.key === key) return;
  collectionRequest = key;
  const {species, rarity, favorites, shiny} = collectionFilters;
  station("collection", {offset:collectionOffset, species, rarity, filters:(favorites?1:0)|(shiny?2:0)})
    .then((reply) => {
      if (collectionKey() !== key) return;
      const {total,fish} = decodeCollectionPage(reply);
      if (collectionOffset && collectionOffset >= total) {
        collectionOffset = Math.max(0, Math.floor((total - 1) / collectionPageSize) * collectionPageSize);
        return;
      }
      collectionData = {key,fish,total};
    })
    .catch((error) => { if (collectionKey() === key) collectionError = {key, message:error.message}; })
    .finally(() => {
      if (collectionRequest === key) collectionRequest = null;
      if (page === "collection" && (collectionKey() === key || !collectionRequest)) render();
    });
}
function releasePayload(entries) {
  const bitmap = new Uint8Array(50);
  let hash = 2166136261;
  for (const fish of entries.sort((a, b) => a.index - b.index)) {
    bitmap[fish.index >> 3] |= 1 << (fish.index & 7);
    for (const value of idBytes(fish.id)) hash = Math.imul(hash ^ value, 16777619);
  }
  return [...bitmap, ...idBytes(hash)];
}
function capacityCard(parent) {
  const capacity = le16(tank, 19), used = le16(tank, 21), price = le16(tank, 24), tier = tank[3];
  const card = tile(parent, "鱼收藏仓库", used + " / " + capacity + " 条", "仓库扩容");
  if (tier === 3) put(card, "p", "已扩容至 400 条");
  else {
    const next = [100,200,400][tier];
    action(card, "扩容到 " + next + " 条 · " + price + " 样本", tankOp.capacity, [tier + 1], money() >= price);
  }
}
function collection() {
  put(host, "h2", "鱼收藏仓库");
  if (!tank) {
    put(host, "p", "当前设备版本在照料页管理记忆指针。");
    return;
  }
  const key = collectionKey();
  const result = collectionData?.key === key ? collectionData : null;
  const fish = result?.fish || [];
  const toolbar = put(host, "div", null, "collection-toolbar");
  put(toolbar, "strong", le16(tank, 21) + " / " + le16(tank, 19) + " 条");
  btn(toolbar, "仓库扩容", () => { category = 0; navigate("store"); });
  const release = btn(toolbar, "", () => {
    const chosen = [...collectionSelection.values()];
    const names = chosen.slice(0, 8).map((entry) => C.names[entry.species] + " #" + entry.id);
    const starred = chosen.filter((entry) => entry.favorite).length;
    const extra = (chosen.length > 8 ? " 等" : "") + (starred ? "\n其中 " + starred + " 条已标星。" : "");
    if (chosen.length && window.confirm("放生这 " + chosen.length + " 条鱼？\n" + names.join("、") + extra))
      command(tankOp.release, releasePayload(chosen)).then(() => { collectionSelection.clear(); render(); })
        .catch((e) => notice(e.message));
  });
  const clear = btn(toolbar, "清除选择", () => { collectionSelection.clear(); render(); }, !collectionSelection.size);
  const updateSelection = () => {
    release.textContent = "批量放生（" + collectionSelection.size + "）";
    release.disabled = !collectionSelection.size || !connected();
    clear.disabled = !collectionSelection.size;
  };
  updateSelection();
  const filters = put(host, "div", null, "fields collection-filters");
  const speciesFilter = select(filters, "物种", [[255,"全部物种"], ...C.names.map((name,i)=>[i,name])], collectionFilters.species);
  const rarityFilter = select(filters, "稀有度", [[255,"全部稀有度"], ...C.ranks.map((name,i)=>[i,name])], collectionFilters.rarity);
  const updateFilter = () => {
    collectionFilters.species = +speciesFilter.value;
    collectionFilters.rarity = +rarityFilter.value;
    collectionOffset = 0;
    collectionError = null;
    render();
  };
  speciesFilter.onchange = rarityFilter.onchange = updateFilter;
  for (const [field,label] of [["favorites","仅看星标"],["shiny","仅看闪光"]]) {
    const wrapper = put(filters, "label", null, "check-row");
    const check = put(wrapper,"input");
    check.type = "checkbox";
    check.checked = collectionFilters[field];
    put(wrapper,"span",label);
    check.onchange = () => { collectionFilters[field] = check.checked; updateFilter(); };
  }
  if (!result) {
    if (collectionError?.key === key) {
      put(host, "p", collectionError.message);
      btn(host, "重新读取收藏", () => { collectionError = null; render(); }, !online);
    } else if (online) {
      put(host, "p", "正在读取这一页收藏。", "small");
      requestCollection(key);
    }
  } else if (!fish.length) {
    put(host, "p", le16(tank,21) ? "没有符合当前筛选的个体。" : "访客愿意留下时，可在观测页标记收藏。");
  }
  const grid = put(host, "div", null, "grid");
  const moving = new Set(tankFish(5, 3).map((entry) => entry.id));
  const seats = residentSeats();
  const firstVacant = seats.find(({fish}) => !fish);
  for (const entry of fish) {
    if (collectionSelection.has(entry.id)) collectionSelection.set(entry.id, entry);
    const box = tankFishCard(grid, entry, moving.has(entry.id) ? "正在移入仓库" : "已入库");
    const star = action(box, entry.favorite ? "★ 已标星" : "☆ 标星", tankOp.favorite, [...idBytes(entry.id), entry.favorite ? 0 : 1]);
    star.className = "star-button";
    star.setAttribute("aria-pressed", String(entry.favorite));
    const label = put(box, "label", null, "check-row");
    const check = put(label, "input");
    check.type = "checkbox";
    check.checked = collectionSelection.has(entry.id);
    put(label, "span", "选择放生");
    check.addEventListener("change", () => {
      if (check.checked) collectionSelection.set(entry.id, entry); else collectionSelection.delete(entry.id);
      updateSelection();
    });
    const seat = select(box, "注册鱼席位", seats.map(({slot, fish}) =>
      [slot, "第 " + (slot + 1) + " 席 · " + (fish ? C.names[fish.species] : "空席")]), firstVacant?.slot ?? 0);
    const enter = btn(box, "", () => {
      const {slot, fish} = seats[+seat.value];
      assignResident(slot, entry, fish).then(() => {
        if (collectionSelection.delete(entry.id)) render();
      }).catch((error) => notice(error.message));
    }, !connected() || moving.has(entry.id));
    const updateEnter = () => { enter.textContent = seats[+seat.value].fish ? "换入鱼缸" : "加入鱼缸"; };
    enter.dataset.assign = entry.id;
    seat.addEventListener("change", updateEnter);
    updateEnter();
  }
  if (result?.total) {
    const pager = put(host,"div",null,"collection-toolbar");
    btn(pager,"上一页",() => { collectionOffset -= collectionPageSize; render(); },!collectionOffset);
    put(pager,"span",`第 ${collectionOffset/collectionPageSize+1} / ${Math.ceil(result.total/collectionPageSize)} 页 · ${result.total} 条`);
    btn(pager,"下一页",() => { collectionOffset += collectionPageSize; render(); },collectionOffset+collectionPageSize>=result.total);
  }
  const rule = tile(host, "自动标记", has(tank[1], 1) ? "符合全部已选条件且愿意留下的访客会进入收藏仓库。" : "研究「自动标记」后启用。");
  if (!has(tank[1], 1)) {
    btn(rule, "查看科技树", () => navigate("tree"));
    return;
  }
  const fields = put(rule, "div", null, "fields");
  const enabled = select(fields, "自动标记", ["停用", "启用"], tank[4]);
  const species = select(fields, "物种", [[255, "任意物种"], ...C.names.map((name, i) => [i, name])], tank[5]);
  const rarity = select(fields, "最低稀有度", C.ranks, tank[6]);
  const shiny = select(fields, "闪光", ["不限", "仅闪光"], tank[7]);
  const trait = select(fields, "词条", [[255, "不限"], ...traits.map((name, i) => [i, name || "无词条"])], tank[8]);
  for (const input of [enabled, species, rarity, shiny, trait]) input.dataset.draft = "";
  action(rule, "保存标记规则", tankOp.rule, () => [+enabled.value, +species.value, +rarity.value, +shiny.value, +trait.value]);
}
const habitats = ["开阔水域", "暖灯区", "冷流区", "遮光幕", "草荫", "沉船阴影"],
  reasons = [
    "",
    "巡游",
    "趋暖",
    "趋凉",
    "追光",
    "避光",
    "追食",
    "受惊",
    "同游玩耍",
    "啃草",
    "装置互动",
    "迁出",
    "休眠",
    "海螺",
  ];
function individual(parent, k) {
  const off = k * 8,
    id = le32(d, off),
    sp = d[off + 4],
    flags = d[off + 7],
    data = Array.from(d.slice(off, off + 4));
  const box = tile(
    parent,
    C.names[sp],
    C.variantNames[d[off + 6]] + " · 成长 " + d[off + 5] + "%" + (flags & 2 ? " · 闪光" : ""),
    "#" + id,
  );
  put(
    box,
    "p",
    "饱食 " +
      d[176 + 3 * k] +
      " · 信赖 " +
      d[177 + 3 * k] +
      " · " +
      (["巡游", "同游", "玩耍", "装置互动", "啃草"][d[178 + 3 * k]] || "巡游"),
  );
  if (k < 10) {
    let local = 303 + 4 * k,
      z = 343 + 5 * k;
    put(box, "p", (habitats[d[z]] || "未归区") + " · " + d[local] + "°C · 光照 " + d[local + 1] + "/4");
    if (d[z + 1] !== 255)
      put(box, "p", habitats[d[z + 1]] + " → " + habitats[d[z]] + " · " + reasons[d[z + 2]]);
    if (flags & 1 && !(flags & 4) && !(flags & 16) && !s[21 + 6 * k])
      action(box, "登记成年指针", 9, [0, ...data]);
  } else {
    if (!(flags & 8)) action(box, "召回个体", 9, [2, ...data], !s[133] && !s[126]);
    action(box, "取消指针", 9, [1, ...data], s[133] !== k - 9);
  }
}
const tankResearchNames = ["探测器升级 · 鱼语", "自动标记", "设备槽扩建", "供电扩容"];
const tankResearchEffects = [
  "解读电子鱼对环境、行为和同伴的短句。",
  "在收藏仓库设定物种、稀有度、闪光和词条条件。",
  "增加一个探测设备槽。",
  "提高可同时运行设备的总供电。",
];
const researchRows = [2, 0, 0, 1, 7, 7, 8, 8, 8, 2, 2, 2, 3, 4, 5, 6];
let treeSelection = 0, treeScroll = 0;

function researchNodes() {
  const nodes = C.tech.map((name, id) => {
    const parent = C.parents[id] - 1;
    const owned = has(tech(), id);
    const unlocked = (parent < 0 || has(tech(), parent)) && (id === 0 || known(11));
    const archives = C.techArchives[id], price = C.prices[id];
    const effect = tank && id === 1 ? "解锁轮廓观测。" : tank && id === 2 ? "解锁全息像素观测。" :
      progression && id===3 ? "常驻鱼的计时样本收入提高 10%。" : C.effects[id];
    const mask = tech() | (1 << id);
    return { id, name, parent, owned, ready: unlocked && money() >= price && full() >= archives,
      branch: C.branchNames[C.branches[id]], effect, price, archives,
      opcode: 4, payload: [mask & 255, mask >> 8, 0, 0, s[14], s[15]] };
  });
  if (tank) tankResearchNames.forEach((name, index) => nodes.push({
    id: C.tech.length + index, name, parent: 0,
    owned: has(tank[1], index), ready: has(tech(), 0), branch: "鱼缸设备",
    effect: tankResearchEffects[index], price: 0, archives: 0,
    opcode: tankOp.research, payload: [index],
  }));
  if(progression)growthResearch.forEach(([name,effect,previous,row],index)=>{
    const parent=previous<0 ? 0 : 16+previous;
    const gate=progression[39+index],price=le16(progression,45+2*index);
    const needsImaging=index===5 && !has(tech(),2);
    nodes.push({id:16+index,name,effect,parent,row,branch:index===4?"藻床":index===5?"外部观测":"席位扩建",
      owned:has(progression[0],index),ready:nodes[parent].owned && !needsImaging && progression[7]>=gate && money()>=price,
      price,gate,needsImaging,opcode:tankOp.research,payload:[4+index]});
  });
  if(progression?.length>=100) ["I","II","III"].forEach((tier,index)=>{
    const at=78+6*index, id=22+index, parent=index?id-1:0;
    const gate=progression[at], price=le16(progression,at+1);
    const effect=`鱼缸关闭后按挂机速度的 ${progression[at+3]}% 采样，最多计 ${progression[at+4]} 小时，单次上限 ${progression[at+5]} 份。`;
    nodes.push({id,name:"离线采样 "+tier,parent,row:12,branch:"归档采样",effect,
      owned:progression[77]>index,ready:nodes[parent].owned && progression[7]>=gate && money()>=price,
      price,gate,opcode:tankOp.research,payload:[10+index]});
  });
  return nodes;
}

function techIcon(parent, id) {
  const icon = put(parent, "span", null, "tech-icon");
  icon.style.backgroundPosition = (-(id % 4) * 48) + "px " + (-Math.floor(id / 4) * 48) + "px";
  icon.setAttribute("aria-hidden", "true");
}

function researchState(node) {
  return node.owned ? "已研究" : node.ready ? "可研究" : "未解锁";
}

function researchDetails(parent, node, nodes) {
  const box = tile(parent, node.name, node.effect, node.branch + " · " + researchState(node));
  box.dataset.tech = node.id;
  const requirements = [
    node.parent >= 0 ? "前置 " + nodes[node.parent].name : "",
    node.price ? node.price + " 样本" : "",
    node.archives ? "完整档案 " + full() + "/" + node.archives : "",
    node.gate ? "图鉴发现 " + progression[7] + "/" + node.gate : "",
    node.needsImaging ? "前置 全息成像" : "",
  ].filter(Boolean);
  if (requirements.length) put(box, "small", requirements.join(" · "));
  if (!node.owned) action(box, "研究 " + node.name, node.opcode, node.payload, node.ready);
}

function research() {
  put(host, "h2", "研究");
  put(host, "p", money() + " 份样本 · " + full() + " 份完整档案");
  const all = researchNodes();
  const pending = all.filter((node) => !node.owned);
  if (!pending.length) put(host, "p", "当前所有研究已完成。");
  else {
    const list = put(host, "div", null, "grid");
    pending.forEach((node) => researchDetails(list, node, all));
  }
}

function techTree() {
  put(host, "h2", "科技树");
  put(host, "p", "沿连线查看前置研究，点选科技查看能力和解锁条件。");
  const nodes = researchNodes();
  const viewport = put(host, "div", null, "research-viewport");
  viewport.tabIndex = 0;
  viewport.setAttribute("aria-label", "科技树，可横向滚动");
  const board = put(viewport, "div", null, "research-board");
  const paths = put(board, "canvas", null, "research-paths");
  paths.setAttribute("aria-hidden", "true");
  const width = progression?1420:952, height = progression?.length>=100?882:progression?810:620, stepX = 234, stepY = 63, cardWidth = 208;
  board.style.width=width+"px";board.style.height=height+"px";
  paths.width = width; paths.height = height;
  const ink = paths.getContext("2d");
  const positions = [];
  const info = put(host, "div", null, "research-detail");
  const cards = [];
  function select(id) {
    treeSelection = id;
    cards.forEach((card, index) => card.setAttribute("aria-pressed", String(index === id)));
    info.replaceChildren();
    researchDetails(info, nodes[id], nodes);
  }
  nodes.forEach((node) => {
    const parent = positions[node.parent];
    const column = parent ? parent.column + 1 : 0;
    const x = 16 + column * stepX, y = 44 + (node.row ?? researchRows[node.id]) * stepY;
    positions.push({column, x, y});
    if (parent) {
      const middle = x - (stepX - cardWidth) / 2;
      ink.beginPath();
      ink.strokeStyle = nodes[node.parent].owned ? "#659f93" : "#38595d";
      ink.lineWidth = 1.5;
      ink.moveTo(parent.x + cardWidth, parent.y + 28);
      ink.lineTo(middle, parent.y + 28);
      ink.lineTo(middle, y + 28);
      ink.lineTo(x, y + 28);
      ink.stroke();
    }
    const card = btn(board, "", () => select(node.id));
    card.className = "research-node";
    card.dataset.tech = node.id;
    card.dataset.state = node.owned ? "done" : node.ready ? "ready" : "locked";
    card.style.left = x + "px"; card.style.top = y + "px";
    techIcon(card, node.id);
    const copy = put(card, "span", null, "research-node-copy");
    put(copy, "strong", node.name);
    put(copy, "small", researchState(node));
    cards.push(card);
  });
  (progression ? ["基础","进阶","深化","专精","扩建","外部观测"] : ["基础","进阶","深化","专精"]).forEach((name, column) => {
    const label = put(board, "div", name, "research-stage");
    label.style.left = (16 + column * stepX) + "px";
  });
  viewport.scrollLeft = treeScroll;
  viewport.addEventListener("scroll", () => { treeScroll = viewport.scrollLeft; }, { passive: true });
  select(Math.min(treeSelection, nodes.length - 1));
}
const catNames = ["水域通行", "鱼食补给", "环境设备", "互动装置"],
  items = [0, 1, 3, 0, 1, 2],
  stations = ["原位", "左水域", "中水域", "右水域", "左底层", "右底层"];
function product(box, type, id, count, form = 2) {
  let n = document.createElement("i");
  n.className = "product-icon";
  n.style.backgroundImage = "url(" + type + ".png)";
  n.style.backgroundSize = "192px " + count * 56 + "px";
  n.style.backgroundPosition = -64 * form + "px " + -56 * id + "px";
  box.prepend(n);
}
function algaeCard(parent, purchase = false) {
  const growth = s[155], stock = tank[23], seconds = le16(tank, 30);
  const name = decorCatalog[tank[18]][0];
  const card = tile(parent, purchase ? "海藻肥料" : "海藻养成", "肥料可让当前藻床在 3 分钟内以双倍速度生长。", name);
  const growthBar = put(card, "progress", null, "atlas-progress algae-progress");
  growthBar.max = 100;
  growthBar.value = growth;
  growthBar.setAttribute("aria-label", "生长 " + growth + "%");
  put(card, "p", "生长 " + growth + "% · 肥料 " + stock + " / " + fertilizerLimit + " 份");
  if (seconds) put(card, "small", "生长加速剩余 " + Math.floor(seconds/60) + " 分 " + seconds%60 + " 秒");
  if (purchase) {
    action(card, stock >= fertilizerLimit ? "库存已满" : "购买一份 · " + fertilizerPrice + " 样本", tankOp.buyFertilizer, [], stock < fertilizerLimit && money() >= fertilizerPrice);
  } else {
    const canApply = stock > 0 && !seconds && growth < 100;
    action(card, growth >= 100 ? "海藻已长满" : seconds ? "加速中" : "施肥", tankOp.useFertilizer, [], canApply);
    if (!stock && growth < 100 && !seconds) btn(card, "去商店补给", () => { category = 1; navigate("store"); });
  }
}
function market(inventory) {
  title(inventory ? "物品仓库" : "补给商店", inventory ? "INVENTORY" : "SUPPLY");
  put(host, "p", (tank ? "" : C.zones[region()] + " · ") + money() + " 份样本" +
    (progression ? " · "+progression[3]+" 枚奇点碎片" : ""));
  tabs(host, tank ? ["缸内装饰", "补给", ...catNames.slice(2),...(progression?["档案珍品"]:[])] : catNames, category, (i) => {
    category = i;
    render();
  });
  let g = put(host, "div", null, "grid");
  if(progression && category===4){relicCards(g,inventory);return;}
  if(playthings && category===3)playthingCards(g,inventory);
  if (tank && category === 0) {
    if (!inventory) capacityCard(g);
    for (const origin of [-1,0,1,2,3]) {
      const matches = decorCatalog.map((item,id) => [item,id]).filter(([item,id]) =>
        item[4] === origin && (!inventory || has(le16(tank,14),id))
      );
      if (!matches.length) continue;
      const group = put(g,"section",null,"decor-suite");
      put(group,"h3",origin < 0 ? "通用布置" : C.zones[origin] + "套装");
      if (origin >= 0) {
        const count = installedSuiteCount(origin);
        put(group,"p","当前布置 " + count + "/3 · 对应鱼种来访权重 +" + (suiteWeights[count]-100) + "%。", "meta");
        put(group,"p","装上底材、礁石、海草分别累进到 +20%、+50%、+90%。");
      }
      const goods = put(group,"div",null,"grid");
      for (const [[name,effect,price,position],id] of matches) {
        const owned = has(le16(tank,14),id);
        const card = tile(goods,name,effect,decorPositions[position]);
        const preview = put(card,"div",null,"decor-swatch");
        preview.dataset.decor = id;
        preview.setAttribute("aria-hidden","true");
        if (owned) action(card,tank[16+position]===id?"已布置":"放入鱼缸",tankOp.place,[position,id],tank[16+position]!==id);
        else action(card,"购买 · " + price + " 样本",tankOp.buy,[id],money()>=price);
      }
    }
    return;
  }
  if (category === 0) {
    C.zones.forEach((name, i) => {
      let owned = has(s[135], i);
      if (inventory && !owned) return;
      let box = tile(
        g,
        name,
        "基础水温 " + C.zoneTemperatures[i] + "°C · 水草 " + s[155 + i] + "%",
        owned ? "已有通行权" : "待开放",
      );
      if (owned) action(box, i === region() ? "当前水域" : "进入 " + name, 3, [i], i !== region());
      else {
        put(box, "p", "前置 · " + C.zones[Math.max(i - 1, 0)] + " · " + C.zoneArchives[i] + " 份完整档案");
        action(
          box,
          "购买通行 · " + C.zonePrices[i] + " 样本",
          10,
          [0, i, 0],
          known(11) && has(s[135], i - 1) && full() >= C.zoneArchives[i] && money() >= C.zonePrices[i],
        );
      }
    });
  }
  if (category === 1) {
    if (tank) algaeCard(g, !inventory);
    C.foodNames.forEach((name, i) => {
      const price=C.foodPrices[i]*(tank?2:1);
      const pacing=progression?.length>=100;
      const capacity=pacing?progression[i?99:97]:C.foodCapacity[i];
      const pack=pacing?progression[98]:C.foodPack[i];
      const effect=pacing && !i ? `每在线 ${progression[96]} 分钟补 1 粒，满 ${capacity} 粒暂停补给。自动喂食机从这里取粮。` : C.foodEffects[i];
      let box = tile(g, name, effect, "库存 " + s[139 + i] + " / " + capacity);
      product(box, "food", i, 4);
      if (!i && !pacing) put(box, "p", "每运行 " + C.rationSeconds + " 秒自动补充 " + C.rationGrant + " 粒。");
      if (!inventory)
        action(
          box,
          "买 " + pack + " 粒 · " + price + " 样本",
          10,
          [2, i, 0],
          known(11) && money() >= price && s[139 + i] + pack <= capacity,
        );
      else
        action(
          box,
          i === s[138] ? "当前选用" : "选用 " + name,
          10,
          [2, i, 1],
          i !== s[138] && s[139 + i] > 0,
        );
    });
  }
  if (category < 2) return;
  const prop = category === 3,
    names = prop ? C.propNames : C.shopNames,
    prices = prop ? C.propPrices : C.shopPrices;
  names.forEach((name, i) => {
    const price=prices[i]*(tank?3:1);
    const owned = has(s[prop ? 136 : 124], i),
      installed = has(s[199 + region() * 8 + (prop ? 1 : 0)], i);
    if (inventory && !owned) return;
    const parent = prop ? -1 : C.shopParents[i] - 1,
      needed = prop ? 0 : C.shopArchives[i],
      pass = prop ? C.propRegions[i] : 0;
    const unlocked =
      known(11) && has(s[135], pass) && (parent < 0 || has(tech(), parent)) && full() >= needed;
    const box = tile(
      g,
      name,
      prop ? C.propEffects[i] : equipmentEffect(i),
      owned ? ((tank && !prop ? has(tank[9], i) : installed) ? "已安装" : "已入库") : "待购置",
    );
    product(box, prop ? "prop" : "device", i, names.length);
    if (tank && !prop) put(box, "p", slotNames[equipmentSlots[i]] + "槽 · 运行耗电 " + operatingPower(i));
    if (!inventory) {
      if (!unlocked)
        put(
          box,
          "p",
          [
            !known(11) ? "完成浅滩首次来访" : "",
            !has(s[135], pass) ? "需通行 " + C.zones[pass] : "",
            parent >= 0 && !has(tech(), parent) ? "需研究 " + C.tech[parent] : "",
            full() < needed ? "完整档案 " + full() + "/" + needed : "",
          ]
            .filter(Boolean)
            .join(" · "),
        );
      action(
        box,
        owned ? "已在仓库" : "购买 · " + price + " 样本",
        prop ? 10 : 8,
        prop ? [1, i, 0] : [i, 0],
        !owned && unlocked && money() >= price,
      );
    } else if (tank && !prop) {
      tankDeviceActions(box, i);
    } else
      action(box, installed ? "从当前水域卸下" : "安装到当前水域", 12, [
        region(),
        prop ? 1 : 0,
        i,
        installed ? 2 : 1,
      ]);
  });
  if (inventory && !g.childElementCount) put(g, "p", "这一栏暂未入库。购买后可在这里安装。");
}
function clues(parent, row) {
  let mask = d[393 + row],
    box = tile(
      parent,
      C.visitorTitles[row],
      C.visitorClues[row],
      "来访线索 · #" + String(C.visitorSpecies[row] + 1).padStart(3, "0"),
    );
  if (mask === 255) {
    put(box, "p", tank ? "完成首访后可以追踪条件。" : "完成首访并开放该水域后可以追踪条件。");
    return;
  }
  let fulfilled = 0;
  for (let n = 0; n < 3; n++) {
    let code = C.visitorConditions[row * 3 + n],
      yes = has(mask, n);
    if (yes) fulfilled++;
    put(
      box,
      "p",
      (yes ? "✓ " : "○ ") +
        C.visitorConditionLabels[code] +
        (yes ? "" : " · " + C.visitorConditionHints[code]),
    );
  }
  put(box, "small", "已满足 " + fulfilled + " / 3 · 自然来访权重 " + C.visitorWeights[fulfilled] + "%");
}
function layout() {
  if (tank) return tankLayout();
  title("分区布置", "HABITAT");
  const area = map < 0 ? region() : map;
  tabs(host, C.zones, area, (i) => {
    map = i;
    render();
  });
  if (!has(s[135], area)) {
    put(host, "p", "取得水域通行后可调整设备和位置。");
    btn(host, "查看水域通行", () => {
      category = 0;
      navigate("store");
    });
    return;
  }
  const head = tile(
    host,
    C.zones[area],
    "水草 " + s[155 + area] + "% · 基础水温 " + C.zoneTemperatures[area] + "°C",
  );
  if (area !== region()) action(head, "进入此水域", 3, [area]);
  let group = section("设备位置与强度");
  for (let i = 0; i < 6; i++) {
    let prop = i >= 3,
      id = items[i],
      name = (prop ? C.propNames : C.shopNames)[id],
      owned = has(s[prop ? 136 : 124], id),
      installed = has(s[199 + 8 * area + (prop ? 1 : 0)], id),
      config = s[201 + 8 * area + i];
    let b = tile(group, name, null, installed ? "已安装" : owned ? "库存中" : "未拥有");
    if (!owned) {
      btn(b, "查看商品", () => {
        category = prop ? 3 : 2;
        navigate("store");
      });
      continue;
    }
    let allowed = stations
      .map((name, j) => [j, name])
      .filter(([j]) => i < 3 || j === 0 || (i === 3 ? j <= 3 : j >= 4));
    let pos = select(b, "布置位置", allowed, config & 7),
      strength = prop
        ? null
        : select(
            b,
            "作用强度",
            [
              [1, "减弱 · 50%"],
              [2, "标准 · 100%"],
              [3, "加强 · 150%"],
            ],
            1 + (config >> 3),
          );
    let acts = put(b, "div", null, "actions");
    action(acts, "保存布置", 11, () => [area, i, +pos.value, strength ? +strength.value : 2]);
    action(acts, installed ? "卸下" : "安装", 12, [area, prop ? 1 : 0, id, installed ? 2 : 1]);
  }
  const cg = section("访客条件");
  C.visitorZones.forEach((zone, i) => {
    if (zone === area) clues(cg, i);
  });
}
function tankDeviceActions(card, item) {
  const slot = equipmentSlots[item];
  const installed = has(tank[9], item), running = has(tank[10], item);
  const busySlot = equipmentSlots.some((s, i) => s === slot && i !== item && has(tank[9], i));
  const available = slot < tank[11] && !busySlot;
  if (installed) {
    action(card, running ? "关机" : "开机", tankOp.equipment, [item, running ? 1 : 2], running || tank[12] + operatingPower(item) <= tank[13]);
    action(card, "卸下", tankOp.equipment, [item, 0]);
    if (!running && tank[12] + operatingPower(item) > tank[13]) put(card, "small", "当前电力不足");
  } else {
    action(card, available ? "安装" : busySlot ? "槽位已有设备" : "槽位尚未解锁", tankOp.equipment, [item, 1], available);
  }
}
function playthingCards(parent,ownedOnly) {
  playCatalog.forEach(([name,description],id)=>{
    const owned=has(playthings[0],id), active=has(playthings[1],id);
    const paused=has(playthings[1],4+id);
    if(ownedOnly && !owned)return;
    const card=tile(parent,name,description,active?(paused?"已布置 · 关机":"已布置"):owned?"已拥有":"互动装置");
    if(!owned){
      const cost=playthings[3+id];
      action(card,"购买 · "+cost+" 样本",tankOp.plaything,[id,2,playthings[2]],money()>=cost);
      return;
    }
    if(id===0){
      const depth=select(card,"悬浮深度",["上层","中层","下层"],playthings[2]);
      action(card,active?"调整深度":"放入鱼缸",tankOp.plaything,()=>[id,1,+depth.value]);
    }else if(!active)action(card,"放入鱼缸",tankOp.plaything,[id,1,playthings[2]]);
    if(active){
      if(id!==0)action(card,paused?"开机":"关机",tankOp.plaything,[id,paused?4:3,playthings[2]]);
      action(card,"收起",tankOp.plaything,[id,0,playthings[2]]);
    }
  });
}
function relicCards(parent,ownedOnly=false,placement=false){
  relicCatalog.forEach(([name,description],id)=>{
    const owned=has(progression[4],id),on=has(progression[5],id);
    if((ownedOnly && !owned) || (placement && id>=6))return;
    const shards=id===3 || id===4, price=le16(progression,23+2*id), gate=progression[15+id];
    const card=tile(parent,name,description,owned?"永久解锁":(shards?"奇点碎片":"样本")+" · 永久解锁");
    if(owned){
      action(card,id>=6?(on?"暂停语料":"启用语料"):(on?"收起":"布置"),tankOp.relic,[id,on?0:1]);
      if(id>=6 && !has(tank[1],0))put(card,"small","研究探测器后才能听见鱼语。");
    }else{
      put(card,"p","图鉴发现 "+progression[7]+"/"+gate+" 种");
      action(card,"购买 · "+price+(shards?" 奇点碎片":" 样本"),tankOp.relic,[id,2],
        progression[7]>=gate && (shards?progression[3]:money())>=price);
    }
  });
  if(!placement)for(const [id,[name,description]] of speechPacks.entries()){
    const owned=has(progression[61],id),active=has(progression[62],id);
    if(ownedOnly && !owned)continue;
    const gate=progression[63+id],price=le16(progression,67+id*2);
    const card=tile(parent,"语料包 · "+name,description,owned?"永久解锁":"样本 · 永久解锁");
    if(owned)action(card,active?"暂停语料":"启用语料",tankOp.speechPack,[id,active?0:1]);
    else{
      put(card,"p","图鉴发现 "+progression[7]+"/"+gate+" 种");
      action(card,"购买 · "+price+" 样本",tankOp.speechPack,[id,2],progression[7]>=gate && money()>=price);
    }
    if(!has(tank[1],0))put(card,"small","研究探测器后可看到鱼语。");
  }
  if(!ownedOnly && !placement)put(parent,"p","图鉴发现 8、12、16、20、24、28 种时，会分别获得奇点碎片。");
}
function environmentSummary(parent) {
  if(!enrichment)return;
  const status=tile(parent,"当前水体","均匀采样九个位置，反映全缸平均值。");
  const temperatureOffset=11+2*C.names.length;
  const temperature=enrichment.length>=temperatureOffset+2
    ? (le16(enrichment,temperatureOffset)/10).toFixed(1) : enrichment[0];
  put(status,"p","水温 "+temperature+"°C · 光照 "+(enrichment[3]/10).toFixed(1)+"/4");
  put(status,"p","舒适 "+enrichment[1]+"/100 · 宁静 "+enrichment[2]+"/100 · 电力 "+enrichment[8]+"/"+enrichment[9]);
  if(progression)put(status,"p","巡游节律 "+progression[75]+"% · "+
    (progression[76]>=60?"夜间低活动":progression[75]>103?"晨昏活跃":"平稳巡游"));
  const effect=tile(parent,"套装加成",null);
  const installed=C.zones.map((name,id)=>[name,enrichment[4+id]]).filter(([,value])=>value);
  put(effect,"p",installed.length ? installed.map(([name,value])=>name+" +"+value+"%").join(" · ") : "当前布置尚未获得生态套装加成。");
  put(effect,"p","当前环境对在缸物种的观测加成平均 +"+enrichment[10+2*C.names.length]+"%。");
  const candidates=C.names.map((name,id)=>({name,id,weight:le16(enrichment,10+id*2)}))
    .filter(({weight})=>weight>100).sort((a,b)=>b.weight-a.weight || a.id-b.id);
  const attraction=tile(parent,"吸引哪些鱼","以下为相对各鱼种基础来访权重的增幅，已计入套装、频段与当前栖地。");
  if(!candidates.length)put(attraction,"p","当前没有来访权重高于基础值的鱼种。");
  else {
    const groups=[...new Set(candidates.map(({id})=>C.zones[C.regions[id]]))];
    put(attraction,"p",groups.join(" · "));
    for(const {name,weight} of candidates.slice(0,6))put(attraction,"p",name+" · +"+(weight-100)+"%");
    if(candidates.length>6){
      const extra=put(attraction,"details");
      put(extra,"summary","其余 "+(candidates.length-6)+" 种");
      for(const {name,weight} of candidates.slice(6))put(extra,"p",name+" · +"+(weight-100)+"%");
    }
  }
}
function tankLayout() {
  put(host, "h2", "鱼缸布置");
  const placed = equipmentSlots.filter((_, i) => has(tank[9], i)).length;
  put(host, "p", "设备槽 " + placed + " / " + tank[11] + " · 电力 " + tank[12] + " / " + tank[13]);
  environmentSummary(section("环境总览"));
  if(progression && (progression[4]&63))relicCards(section("档案陈设"),true,true);
  const decor = section("缸内装饰");
  decorPositions.forEach((name, position) => {
    const item = tank[16 + position], [title, effect] = decorCatalog[item];
    const origin = decorCatalog[item][4];
    const count = origin >= 0 ? installedSuiteCount(origin) : 0;
    const card = tile(decor, title, effect, origin >= 0 ?
      name + " · " + C.zones[origin] + " " + count + "/3 · 权重 +" + (suiteWeights[count]-100) + "%" : name);
    const options = decorCatalog.flatMap(([label,,,slot], id) => slot === position && has(le16(tank, 14), id) ? [[id, label]] : []);
    const choice = select(card, "替换装饰", options, item);
    action(card, "应用", tankOp.place, () => [position, +choice.value]);
  });
  algaeCard(section("海藻生长"));
  if(playthings)playthingCards(section("互动装置"),false);
  const slots = section("背景设备槽");
  slotNames.forEach((name, slot) => {
    const candidates = equipmentSlots.flatMap((key, i) => key === slot && has(s[124], i) ? [i] : []);
    const item = candidates.find((id) => has(tank[9], id));
    const state = slot >= tank[11] ? "尚未解锁" : item === undefined ? "空槽" : has(tank[10], item) ? "运行中" : "已安装 · 关机";
    const card = tile(slots, name, item === undefined ? null : C.shopNames[item] + " · " + equipmentEffect(item), state);
    if (item !== undefined) tankDeviceActions(card, item);
    else if (slot < tank[11] && candidates.length) {
      const choice = select(card, "选择设备", candidates.map((id) => [id, C.shopNames[id]]), candidates[0]);
      action(card, "安装设备", tankOp.equipment, () => [+choice.value, 1]);
    }
  });
  const placement = section("设备位置与强度");
  items.forEach((item, i) => {
    const prop = i >= 3;
    if (!has(s[prop ? 136 : 124], item)) return;
    const card = tile(placement, (prop ? C.propNames : C.shopNames)[item], null);
    const config = s[201 + i];
    const location = select(card, "安装位置", stations.map((label, id) => [id, label]).filter(([id]) => !prop || !id || (i === 3 ? id <= 3 : id >= 4)), config & 7);
    const strength = prop ? null : select(card, "作用强度", [[1,"轻"],[2,"中"],[3,"强"]], 1 + (config >> 3));
    action(card, "应用位置", 11, () => [0, i, +location.value, strength ? +strength.value : 2]);
    if (prop) {
      const active = has(s[200], item);
      action(card, active ? "移除装置" : "放入鱼缸", 12, [0, 1, item, active ? 2 : 1]);
    }
  });
  const visitorClues = section("来访线索");
  C.visitorTitles.forEach((_, index) => clues(visitorClues, index));
}
function tankPresets() {
  put(host, "h2", "鱼缸预设");
  if (!tank) {
    put(host, "p", "当前设备版本尚无预设。");
    return;
  }
  const start = 32 + 19 * 8;
  const groups = [[1,"鱼缸布置"], [2,"注册鱼阵容"], [4,"设备配置"], [7,"整缸预设"]];
  const grid = put(host, "div", null, "grid");
  for (let i = 0; i < 4; i++) {
    const offset = start + 33 * i, saved = tank[offset] & 7;
    const name = groups.find(([mask]) => mask === saved)?.[1] || "空";
    const custom=labels?.presets?.[i+1];
    const card = tile(grid, custom || "预设 " + (i + 1), null, name);
    if(labels)btn(card,"命名",()=>editLabel("preset",i+1,custom),!connected());
    const choice = select(card, "保存类型", groups, saved || (i === 3 ? 7 : groups[i][0]));
    choice.dataset.draft = "";
    action(card, "保存当前配置", tankOp.preset, () => [i, +choice.value]);
    const missing = !!(tank[offset] & 128);
    action(card, missing ? "阵容中的鱼已放生" : "应用预设", tankOp.preset, [i, 0], saved && !missing);
  }
}
function fig(parent, sp, col, row, classes = "") {
  let n = put(parent, "div", null, "figure " + (row === 6 ? "unknown " : "") + classes);
  n.style.backgroundImage = "url(fish" + String(sp + 1).padStart(2, "0") + ".png)";
  n.style.backgroundPosition = ((row === 6 ? 0 : col) * 100) / 3 + "% " + (row * 100) / 6 + "%";
  n.setAttribute("role", "img");
  n.setAttribute(
    "aria-label",
    row === 6 ? "未记录的黑色剪影" : C.names[sp] + " · " + C.variantNames[row % 3] + (row >= 3 ? "闪光" : ""),
  );
  return n;
}
const atlasAliases = {
  温暖:"喜温暖",暖水:"喜温暖",喜欢温暖:"喜温暖",凉水:"喜凉水",喜欢凉水:"喜凉水",
  热闹:"喜热闹",喜欢热闹:"喜热闹",安静:"喜安静",喜欢安静:"喜安静",
  浅滩:"栈区浅滩",栈区浅谈:"栈区浅滩",底栖:"底栖生物",
};
function atlasWords(query) {
  return query.trim().split(/[　\s,，、+]+/).filter(Boolean).map((word) => Object.hasOwn(atlasAliases,word) ? atlasAliases[word] : word);
}
function atlasMatch(id, word) {
  const social=36+(id*17+C.rarities[id]*5)%35;
  const isBottom=(C.bottomSpecies||[]).includes(id);
  if (word==="喜温暖") return C.temperatureMin[id]>=23;
  if (word==="喜凉水") return C.temperatureMax[id]<=21;
  if (word==="喜热闹") return social>=50;
  if (word==="喜安静") return social<50;
  if (word==="底栖生物") return isBottom;
  if (word==="水域生物") return !isBottom;
  if (word==="已发现") return known(id);
  if (word==="未发现") return !known(id);
  if (word==="已见闪光") return [3,4,5].some((form) => cardKnown(id,form));
  if (C.zones.includes(word)) return C.zones[C.regions[id]]===word;
  if (C.ranks.includes(word.toUpperCase())) return C.ranks[C.rarities[id]]===word.toUpperCase();
  if (C.foodNames.includes(word)) return C.foodNames[C.favoriteFood[id]]===word;
  return C.names[id].toLowerCase().includes(word.toLowerCase());
}
function atlas() {
  title("记忆图鉴", "FIELD ARCHIVE");
  if(benthic && selectedBenthic>=0){
    const type=selectedBenthic;
    const animal=bedSpecies[type];
    const known=has(benthic[0],type);
    btn(host,"返回图鉴",()=>{selectedBenthic=-1;render();});
    const box=tile(host,known?animal.name:"未发现的底栖生物",known?animal.habit:animal.hint,"底栖图鉴");
    if(known){
      benthicArt(box,type,pose,animal.name);
      tabs(box,["字符态","轮廓态","全息态"],pose-1,k=>{pose=k+1;render();});
      put(box,"p",has(benthic[1],type)?"已收养过":"已观测 · 可投喂后收养");
    }
    return;
  }
  const bottom = C.bottomSpecies || [];
  if (selected < 0) {
    let total = 0;
    for (let i = 0; i < C.names.length; i++) for (let k = 0; k < 6; k++) if (cardKnown(i, k)) total++;
    put(
      host,
      "p",
      C.names.filter((_, i) => known(i)).length +
        " / " +
        C.names.length +
        " 种鱼已发现 · " +
        total +
        " / " +
        C.names.length * 6 +
        " 张色型卡"+(benthic?" · 底栖居民 "+bedSpecies.filter((_,type)=>has(benthic[0],type)).length+"/2":""),
    );
    const queries=put(host,"div",null,"atlas-query");
    const queryLabel=put(queries,"label","按词条筛选");
    const query=put(queryLabel,"input");
    query.type="search";
    query.placeholder="例如 喜温暖 喜热闹 栈区浅滩";
    query.value=atlasQuery;
    query.dataset.atlasSearch="true";
    const options=put(queries,"div",null,"atlas-presets");
    const terms=["喜温暖","喜凉水","喜热闹","喜安静",...C.zones,"底栖生物","水域生物",
                 ...C.ranks,"已发现","已见闪光",...C.foodNames];
    for (const word of terms){
      const preset=btn(options,word,()=>{
        query.value=[...new Set([...atlasWords(query.value),word])].join(" ");
        filter();
      });
      preset.dataset.atlasPreset=word;
    }
    btn(options,"清空",()=>{query.value="";filter();});
    const matchCount=put(host,"p",null,"atlas-match-count");
    matchCount.setAttribute("aria-live","polite");
    const grid=put(host,"div",null,"atlasgrid atlas-cards");
    const entries=[];
    const bedEntries=[];
    function filter() {
      atlasQuery=query.value;
      const words=atlasWords(atlasQuery);
      let count=0;
      entries.forEach((card,id)=>{
        const visible=words.every((word)=>atlasMatch(id,word));
        card.hidden=!visible;
        if(visible)++count;
      });
      bedEntries.forEach((card,type)=>{
        const allowed=["底栖生物",has(benthic[0],type)?"已发现":"未发现",bedSpecies[type].name];
        const visible=words.every(word=>allowed.some(value=>value.includes(word)));
        card.hidden=!visible;
        if(visible)++count;
      });
      matchCount.textContent=count ? "符合筛选 · "+count+" 种" : "没有同时符合这些词条的鱼。";
    }
    query.addEventListener("input",filter);
    C.names.forEach((name,i)=>{
      const first = Array.from({ length: 6 }, (_, k) => k).find((k) => cardKnown(i, k));
      const hasShiny = [3,4,5].some((k) => cardKnown(i,k));
      let b = btn(grid, "", () => {
        selected = i;
        cardNo = first ?? 0;
        pose = 3;
        render();
      });
      b.className = "fishcard archive-card " + (known(i) ? "tier-" + C.rarities[i] : "unrecorded");
      entries.push(b);
      b.dataset.fish=i;
      const cardArt = put(b, "span", null, "archive-art");
      fig(cardArt, i, 0, first ?? (known(i) ? 0 : 6));
      put(b, "span", "#" + String(i + 1).padStart(3, "0") + (hasShiny ? " · ✦ 闪光" : ""), "meta");
      put(b, "strong", known(i) ? name : "未发现");
      const count = Array.from({length:6}, (_, k)=>cardKnown(i,k)).filter(Boolean).length;
      put(b, "small", (bottom.includes(i) ? "底栖 · " : "") + count + " / 6 色型");
      const bar = put(b, "progress", null, "atlas-progress");
      bar.max = 100; bar.value = progress(i); bar.setAttribute("aria-label","物种解析 " + progress(i) + "%");
    });
    if(benthic)bedSpecies.forEach(({name},type)=>{
      const known=has(benthic[0],type);
      const card=btn(grid,"",()=>{
        selectedBenthic=type;
        pose=3;
        render();
      });
      card.className="fishcard archive-card "+(known?"tier-0":"unrecorded");
      card.dataset.benthicCard=type;
      bedEntries.push(card);
      const art=put(card,"span",null,"archive-art"+(known?"":" benthic-silhouette"));
      benthicArt(art,type,3,known?name:"底栖生物剪影");
      put(card,"strong",known?name:"未发现");
      put(card,"small","底栖 · "+(has(benthic[1],type)?"已收养过":known?"已观测":"待观测"));
    });
    filter();
    return;
  }
  let i = selected;
  btn(host, "返回图鉴", () => {
    selected = -1;
    render();
  });
  let b = tile(
    host,
    known(i) ? C.names[i] : "未发现的物种",
    null,
    "#" +
      String(i + 1).padStart(3, "0") +
      " · " +
      (known(i) ? C.ranks[C.rarities[i]] + " · " : "") +
      "解析 " +
      progress(i) +
      "%",
  );
  let hasCard = cardKnown(i, cardNo);
  const cardDisplay = put(b, "figure", null, "archive-display " +
    (known(i) ? "tier-" + C.rarities[i] : "unrecorded") +
    (hasCard ? (cardNo >= 3 ? " radiance" : " recorded") : " silhouette"));
  const art = put(cardDisplay, "div", null, "archive-art");
  fig(
    art,
    i,
    pose,
    hasCard ? cardNo : 6,
    "specimen " + (hasCard ? (cardNo >= 3 ? "shiny" : cardNo === 2 ? "cool" : "") : ""),
  );
  put(
    cardDisplay,
    "figcaption",
    C.variantNames[cardNo % 3] +
      (cardNo >= 3 ? " · 闪光" : " · 常规") +
      " · " +
      (hasCard ? "永久收录" : "待观测") + (bottom.includes(i) ? " · 底栖生物" : ""),
  );
  tabs(b, ["字符态", "轮廓态", "全息态"], pose - 1, (k) => {
    pose = k + 1;
    render();
  });
  const cards = put(b, "div", null, "atlasgrid");
  for (let k = 0; k < 6; k++) {
    let item = btn(cards, "", () => {
      cardNo = k;
      render();
    });
    item.className = "fishcard archive-card variant-card " +
      (cardKnown(i,k) ? (k>=3?"radiance tier-3":"tier-"+C.rarities[i]) : "unrecorded");
    item.setAttribute("aria-current", String(k === cardNo));
    fig(put(item,"span",null,"archive-art"), i, 0, cardKnown(i, k) ? k : 6);
    put(item, "span", C.variantNames[k % 3] + (k >= 3 ? " · 闪光" : " · 常规"));
  }
  if (known(i)) {
    put(b, "h4", "原色识别");
    put(b, "p", C.cues[i]);
    if (progress(i) >= 40) {
      put(b, "h4", "习性与水域");
      put(b, "p", C.zones[C.regions[i]] + " · " + C.habits[i]);
    }
    if (progress(i) >= 80) {
      put(b, "h4", "偏好");
      put(
        b,
        "p",
        C.beacons[C.affinities[i]] +
          " · 喜食 " +
          C.foodNames[C.favoriteFood[i]] +
          " · " +
          C.temperatureMin[i] +
          "–" +
          C.temperatureMax[i] +
          "°C",
      );
      put(b, "p", C.envNames.map((t, j) => t + " " + C.speciesEnv[3 * i + j] + "/4").join(" · "));
    }
    if (progress(i) === 100) {
      put(b, "h4", "记忆故事");
      put(b, "p", C.stories[i]);
    }
  }
  let row = C.visitorSpecies.indexOf(i);
  if (row >= 0) clues(host, row);
}
function journal() {
  title("观测日志", "STATION LOG");
  if(progression)storyCard(host,true);
  if (!events.length) {
    put(host, "p", "当前尚无观测快照。");
    return;
  }
  events.forEach((e) => {
    let kind = e[10],
      sp = e[8],
      name = (kind === 4 ? C.tech : C.names)[sp] || "观测站";
    tile(
      host,
      C.events[kind] || "生态事件",
      name + " · " + (C.zones[e[9]] || ""),
      new Date(le32(e, 4) * 1000).toLocaleString(),
    );
  });
}
const eventMedals = [
  ["第一条记录", "记录首次物种发现。"],
  ["读懂游姿", "记录一次物种解析突破。"],
  ["留心一刻", "记录一次标志性鱼类行为。"],
  ["探针点亮", "完成一次设备研究。"],
  ["尝到第一口", "任一物种首次吃到鱼食。"],
  ["熟悉的投喂时间", "同一物种吃到 10 次鱼食。"],
  ["鱼缸食堂", "同一物种吃到 50 次鱼食。"],
  ["玻璃后的巨影", "鱼缸中出现远处巨影。"],
  ["浮游星带", "鱼缸中出现浮游光带。"],
  ["三连跃水", "鱼缸中发生接连跃水。"],
  ["无风起纹", "鱼缸中出现自发波纹。"],
  ["欢迎留下", "第一次收养临时访客。"],
  ["换一位同伴", "将仓库里的鱼换入常驻席。"],
  ["草尖发芽", "成功给海藻施肥一次。"],
  ["银鳞掠过", "见到贴水巡航的银鳞小鱼群。"],
  ["海床灯队", "见到贴近海床移动的萤点小鱼群。"],
  ["水下珠帘", "见到自然升起的野生气泡帘。"],
];
let medalTab = 0, medalPage = 0;

function achievements() {
  put(host, "h2", "成就");
  const found = C.names.filter((_, id) => known(id)).length;
  const stages = [
    ["打开观测站", "发现第一种鱼，解锁字符观测阶段。", found > 0],
    ["第一位访客", "完成最初的浅滩来访。", known(11)],
    ["见到轮廓", "完成轮廓成像研究。", has(tech(), 1)],
    ["完整成像", "完成全息成像研究。", has(tech(), 2)],
    ["准备好新家", "收养一位临时访客。", has(achievementFlags, 11)],
    ["小小图鉴", "发现至少 5 种鱼。", found >= 5],
    ["半缸谱系", "发现至少 14 种鱼。", found >= 14],
    ["完整鱼缸图鉴", "发现全部 28 个物种。", found === C.names.length],
  ];
  const species = C.names.map((name, id) => ["初遇 " + name, "发现此物种。", known(id)]);
  const forms = [];
  C.names.forEach((name, id) => {
    for (let form = 1; form < 6; form++) {
      const color = C.variantNames[form % 3] + (form >= 3 ? "闪光" : "异色");
      forms.push([name + " · " + color, "记录此色型到图鉴。", cardKnown(id, form)]);
    }
  });
  const moments = eventMedals.map(([name, note], index) => [name, note, has(achievementFlags, index)]);
  const firstEncounters = [7, 8, 9].every((bit) => has(achievementFlags, bit));
  const allEncounters = firstEncounters && [14, 15, 16].every((bit) => has(achievementFlags, bit));
  const fullPalette = C.names.some((_, id) => [0, 1, 2, 3, 4, 5].every((form) => cardKnown(id, form)));
  const advanced = [
    ["夜班放映员","遇到鲸影、浮游光带和三连跃水。","多留意远处巨影、漂浮的光带和水面上连续跃出的鱼。",firstEncounters],
    ["缸中六幕","收齐全部六种低频偶遇。","鲸影、光带、跃水、两个鱼群和自然气泡帘都算。",allEncounters],
    ["同一条鱼的六个宇宙","收齐同一物种的六种色型。","从同种鱼的三款普通色开始，再找对应的三款闪光色。",fullPalette],
    ["传球三连","25 秒内让三条不同的常驻鱼撞到皮球。","看鱼最常游在哪一层，把皮球调到那里。",has(achievementFlags,17)],
    ["给路过的鲸一张唱片","鲸影进入鱼缸时留声机正在运行。","把留声机留在缸里。远处巨影会偶尔从后景游过。",has(achievementFlags,18)],
    ["满负荷小剧场","五个研究解锁后的背景槽全部运行，耗电恰好为 10。","先扩建槽位和供电，再调整灯、水流或滤镜的强度。",has(achievementFlags,19)],
    ["每一层都有光","图鉴收录每个栖息类群至少一种闪光鱼。","在图鉴叠加栖地与闪光词条，检查还缺哪个类群。",C.zones.every((_,region)=>C.names.some((_,id)=>C.regions[id]===region && [3,4,5].some(form=>cardKnown(id,form))))],
  ].map(([name,note,hint,earned])=>[earned?name:"隐藏成就",earned?note:"线索 · "+hint,earned]);
  const groups = [stages,species,forms,moments,advanced];
  tabs(host, ["阶段","物种","异色与闪光","事件","进阶与隐藏"], medalTab, (next) => { medalTab = next; medalPage = 0; render(); });
  const records = groups[medalTab], pageSize = 24;
  put(host, "p", records.filter((record) => record[2]).length + " / " + records.length + " 已解锁");
  const grid = put(host, "div", null, "grid achievement-grid");
  records.slice(medalPage * pageSize, (medalPage + 1) * pageSize).forEach(([name,note,earned]) => {
    const item = tile(grid,name,note,earned?"已解锁":"未解锁");
    item.dataset.earned=String(earned);
  });
  if (records.length > pageSize) {
    const footer = put(host,"div",null,"collection-toolbar");
    btn(footer,"上一页",() => { --medalPage;render(); },medalPage===0);
    put(footer,"span", (medalPage+1) + " / " + Math.ceil(records.length/pageSize));
    btn(footer,"下一页",() => { ++medalPage;render(); },(medalPage+1)*pageSize>=records.length);
  }
}

const modes = ["自动跟随", "字符态", "轮廓态", "全息态"];
function actualMode() {
  return s[95] || (tech() & 4 ? 3 : tech() & 2 ? 2 : 1);
}
function modeReady(m) {
  return m < 2 || has(tech(), m - 1);
}
function controlBytes(form) {
  return [...s.slice(88, 95), form, s[99]];
}
let levelState = "idle", levelRunning = false;
const levelMessage = {
  idle: "把设备放到希望作为水平基准的位置，保持静止约 2 秒。",
  sampling: "正在采样，请保持设备静止。",
  success: "校准完成，已经保存新的水平基准。",
  moved: "校准失败，采样时检测到设备晃动。请放稳后重试。",
  unavailable: "校准失败，设备未返回足够的姿态数据。",
  error: "校准失败，未能保存新的水平基准。",
};
function renderLevelStatus() {
  const status = $("level-status");
  if (status) status.textContent = levelMessage[levelState];
  const button = $("level-start");
  if (button) button.disabled = !online || levelRunning;
}
async function startLevelCalibration() {
  if (levelRunning) return;
  levelRunning = true;
  levelState = "sampling";
  renderLevelStatus();
  try {
    let result = await station("level", { action: "start" });
    for (let i = 0; result.state === "sampling" && i < 12; i++) {
      await new Promise((done) => setTimeout(done, 300));
      result = await station("level", { action: "status" });
    }
    levelState = result.state === "sampling" ? "unavailable" : result.state;
  } catch {
    levelState = "unavailable";
  } finally {
    levelRunning = false;
    renderLevelStatus();
  }
}
async function syncStationClock(action) {
  const now = new Date();
  const state = await station("clock", {action, epoch: Math.floor(now.getTime()/1000), zone: -now.getTimezoneOffset()});
  if (state.state === "save-failed") throw Error("设备未能保存时区，请检查 SD 卡。");
  clockState = state;
  showStationTime();
}
function showStationTime() {
  const field = document.getElementById("station-time");
  if (!field || !clockState) return;
  const {epoch, zone, configured} = clockState;
  if (!epoch || !configured) {
    field.textContent = "等待本地时间校准。";
    return;
  }
  const clock = new Date((epoch + zone*60)*1000);
  const offset = String(Math.floor(Math.abs(zone)/60)).padStart(2,"0") + ":" + String(Math.abs(zone)%60).padStart(2,"0");
  field.textContent = clock.toLocaleTimeString("zh-CN", {timeZone:"UTC",hour12:false}) + " · UTC" + (zone < 0 ? "−" : "+") + offset;
}
function saveSettings(parent) {
  const card=tile(parent,"存档管理","备份包含鱼群、图鉴、样本、布置、科技、成就和自定义名称。");
  const actions=put(card,"div",null,"actions");
  const picker=put(card,"input");
  picker.type="file";picker.accept=".json,application/json";picker.hidden=true;
  const status=put(card,"p",null,"meta");
  status.setAttribute("role","status");
  function errorText(error){
    if(error.status===400)return "无法读取存档。文件可能已损坏或版本不兼容。";
    if(error.status===409)return "本次确认已失效，请重新开始。";
    if(error.status===413)return "存档文件超过允许的大小。";
    return error.message;
  }
  async function replaced(message){
    seenSnapshot="";collectionData=null;collectionSelection.clear();
    collectionOffset=0;lastView="";
    notice(message);
    await poll(true);
  }
  const download=btn(actions,"导出存档",async()=>{
    download.disabled=true;status.textContent="正在从设备读取存档…";
    try{
      const save=await station("save",{action:"export"});
      const href=URL.createObjectURL(new Blob([JSON.stringify(save,null,2)],{type:"application/json"}));
      const day=new Date().toLocaleDateString("sv-SE");
      const link=put(document.body,"a");
      link.href=href;link.download="遗忘内存池-"+day+".save.json";
      link.click();link.remove();
      setTimeout(()=>URL.revokeObjectURL(href),2000);
      status.textContent="存档已导出。";
    }catch(error){status.textContent=errorText(error);}
    finally{download.disabled=false;}
  },!connected());
  btn(actions,"导入存档",()=>picker.click(),!connected());
  picker.onchange=async()=>{
    const file=picker.files[0];picker.value="";
    if(!file)return;
    if(file.size>65536){status.textContent="存档文件超过允许的大小。";return;}
    let backup;
    try{
      backup=JSON.parse(await file.text());
      if(backup?.format!=="legacy-memory-pool-save" || backup.version!==1)throw Error();
    }catch(_){status.textContent="请选择遗忘内存池导出的 JSON 存档。";return;}
    if(!confirm("导入「"+file.name+"」会替换当前鱼缸的进度。继续导入吗？"))return;
    status.textContent="正在检查并写入存档…";
    try{
      await station("save",{action:"import",backup});
      status.textContent="存档已导入。";
      await replaced("存档已导入。");
    }catch(error){status.textContent=errorText(error);}
  };
  btn(actions,"重置进度",()=>{
    const dialog=put(document.body,"dialog",null,"swap-fish-dialog");
    put(dialog,"h2","重置鱼缸进度");
    put(dialog,"p","重置会清除鱼群、图鉴、样本、装饰、科技、成就和自定义名称，开启新档。");
    put(dialog,"p","可以先取消，再导出当前存档。");
    const message=put(dialog,"p",null,"meta");
    message.setAttribute("role","status");
    const controls=put(dialog,"div",null,"actions");
    const next=btn(controls,"继续到第二次确认",async()=>{
      next.disabled=true;
      try{
        const {challenge}=await station("save",{action:"prepare-reset"});
        if(!dialog.open)return;
        const entry=put(put(dialog,"label","输入「重置」以确认"),"input");
        entry.autocomplete="off";entry.maxLength=12;
        controls.replaceChildren();
        const commit=btn(controls,"确认重置",async()=>{
          commit.disabled=true;cancel.disabled=true;message.textContent="正在重置进度…";
          try{
            await station("save",{action:"reset",confirm:entry.value.trim(),challenge});
            dialog.close();
            await replaced("已重置进度并开启新档。");
          }catch(error){
            message.textContent=errorText(error);
            cancel.disabled=false;
          }
        },true);
        const cancel=btn(controls,"取消",()=>dialog.close());
        entry.addEventListener("input",()=>{commit.disabled=entry.value.trim()!=="重置" || cancel.disabled;});
        dialog.addEventListener("cancel",event=>{if(cancel.disabled)event.preventDefault();});
        entry.focus();
      }catch(error){message.textContent=errorText(error);next.disabled=false;}
    });
    btn(controls,"取消",()=>dialog.close());
    dialog.addEventListener("close",()=>dialog.remove(),{once:true});
    dialog.showModal();
  },!connected() || !!pending);
}
function settings() {
  title("探针设置", "SETTINGS");
  if(progression)saveSettings(host);
  if(progression){
    const optics=tile(host,"棱镜滤镜","显示在设备鱼缸画面上。");
    const choice=select(optics,"显像模式",filterNames,progression[6]);
    action(optics,"应用滤镜",tankOp.filter,()=>[+choice.value],has(tech(),1));
    if(!has(tech(),1))put(optics,"small","研究轮廓成像后可使用。");
  }
  let f = put(host, "div", null, "fields");
  let a = select(f, "夜间调暗", ["关闭", "开启"], s[92]),
    z = select(f, "静置降帧", ["关闭", "开启"], s[93]),
    v = select(f, "播放音效", ["静音", "轻柔", "明亮"], s[94]);
  function timeField(title, off) {
    let l = put(f, "label", title),
      inp = put(l, "input");
    inp.type = "time";
    let n = le16(s, off);
    inp.value = String(Math.floor(n / 60)).padStart(2, "0") + ":" + String(n % 60).padStart(2, "0");
    return inp;
  }
  let from = timeField("开始调暗", 88),
    to = timeField("恢复亮度", 90),
    flow = select(f, "姿态带动水流", ["开启", "关闭"], s[99] & 1),
    mic = select(f, "环境声音感应", ["开启", "关闭"], (s[99] >> 1) & 1);
  action(f, "保存设置", 5, () => {
    let minutes = (i) => {
      if (!i.value) throw Error("请填写时间");
      let [h, m] = i.value.split(":").map(Number);
      return h * 60 + m;
    };
    let start = minutes(from),
      end = minutes(to);
    return [
      start & 255,
      start >> 8,
      end & 255,
      end >> 8,
      +a.value,
      +z.value,
      +v.value,
      s[95],
      +flow.value | (+mic.value << 1),
    ];
  });
  let network = section("设备连接");
  if (clockState) {
    const clock = tile(network, "鱼缸时钟");
    put(clock, "p").id = "station-time";
    showStationTime();
    btn(clock, "用本机时间校准", () => {
      syncStationClock("sync").then(() => notice("鱼缸时钟已校准")).catch((error) => notice(error.message));
    }, !online);
  }
  if (tank) {
    const level = tile(network, "水平校准");
    const status = put(level, "p", levelMessage[levelState]);
    status.id = "level-status";
    status.setAttribute("aria-live", "polite");
    btn(level, "校准为水平", startLevelCalibration, !online || levelRunning).id = "level-start";
  }
  if (tank) {
    const fishSpeech = tile(network, "鱼语", has(tank[1], 0) ? "探测器已能解读鱼语。" : "升级探测器后解锁。");
    if (has(tank[1], 0)) action(fishSpeech, tank[2] ? "开启显示" : "关闭显示", tankOp.speech, [tank[2] ? 0 : 1]);
  }
  tile(network, "本地 Wi-Fi", location.host, online ? "已连接" : "正在自动重连");

}
function viewModes(parent) {
  let hero = tile(parent, "观测形态", null, "棱镜当前显示 · " + modes[actualMode()]);
  hero.classList.add("hero", "modes");
  let group = put(hero, "div", null, "modegrid");
  for (let m = 1; m <= 3; m++) {
    let ready = modeReady(m),
      active = actualMode() === m;
    let button = btn(
      group,
      "",
      () => {
        if (!ready) {
          navigate("tech");
          notice("研究「" + C.tech[m - 1] + "」后解锁" + modes[m]);
        } else command(5, controlBytes(m)).catch((e) => notice(e.message));
      },
      ready && (!online || busy || !!pending),
    );
    button.dataset.mode = m;
    button.setAttribute("aria-current", String(active));
    fig(button, 0, m, 0, "mode-icon");
    put(button, "strong", modes[m]);
    put(button, "small", active ? "正在显示" : ready ? "可切换" : "需" + C.tech[m - 1]);
  }
  let line = put(hero, "div", null, "modefoot");
  put(line, "span", s[95] ? "已锁定 " + modes[s[95]] : "自动跟随设备研究");
  let auto = action(line, "恢复自动", 5, () => controlBytes(0), !!s[95]);
  auto.dataset.mode = 0;
}
const navGroups = {
  overview: ["观测", ["overview", "collection", "tech", "tree"]],
  layout: ["布置", ["layout", "presets", "store", "warehouse"]],
  atlas: ["图鉴", ["atlas"]],
  conch: ["海螺", ["conch"]],
  more: ["更多", ["settings", "journal", "achievements"]],
};
const nav = document.querySelector("nav");
nav.replaceChildren();
for (const [key, [name, members]] of Object.entries(navGroups)) {
  let b = btn(nav, name, () => navigate(members[0]));
  b.dataset.nav = key;
  b.dataset.page = members[0];
}
function subnav() {
  let members = Object.values(navGroups).find(([, group]) => group.includes(page))[1];
  if (members.length < 2) return;
  let row = put(host, "div", null, "subnav");
  members.forEach((key) => {
    let b = btn(row, pages[key], () => navigate(key));
    b.dataset.page = key;
    b.setAttribute("aria-current", String(key === page));
  });
}
poll();
