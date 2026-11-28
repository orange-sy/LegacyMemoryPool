<p align="center">
  <img src="docs/media/hero.jpg" width="920" alt="遗忘内存池的赛博鱼缸。点阵鱼群游过深色水体，水草沿着海床生长。">
</p>

# 遗忘内存池

一款运行在 **HoloCubic** 上的赛博鱼缸养成游戏。鱼群在设备上游动。电脑、平板和手机连上同一局域网，就能打开控制台照料它们。

**[下载 1.0.1 安装包](https://github.com/orange-sy/LegacyMemoryPool/releases/download/v1.0.1/LegacyMemoryPool-HoloCubic-1.0.1.zip)** · [发布页与校验文件](https://github.com/orange-sy/LegacyMemoryPool/releases/tag/v1.0.1) · [安装与回退](docs/INSTALL.md) · [WorkBuddy 安装提示词 · 只填 IP](docs/AGENT-DEPLOY.md)

> 阵列停止运转前，一份未释放的内存镜像被留在了深处。多年后，探针重新亮起，黑暗里还有东西在摆尾。你接手了一座观测站，也接手了这口鱼缸。

## 1.0.1 更新

- 饱食度在线和离线均每 15 分钟下降 1 点。基础鱼食开局 24 粒，每运行 30 分钟补 1 粒，满 24 粒暂停补给。
- 常驻鱼的计时样本产出约减半，图鉴解析及其里程碑奖励也放慢。科技树新增三级离线采样，逐级增加结算比例、时长和数量上限。
- 已有存档启动时会短暂显示离线获得的样本。升级旧档后的首次启动先建立时间记录。

## 缸里的日常

投下一粒鱼食，等路过的小鱼吃过，再决定要不要收养它。鱼会按自己的脾气挑水层、光照和藏身处，礁蟹和蜗牛则住在海床上。换一丛草、一块礁石或一片底床，也会改变鱼缸的环境和来访鱼种。

<p align="center">
  <img src="docs/media/whale-encounter.gif" width="560" alt="游戏中的鲸影偶遇。一头青色像素鲸从鱼群和水草后经过。">
  <br><sub>鲸影偶尔经过。放一会儿，也许会看到别的动静。</sub>
</p>

## 打开观测站

从字符到轮廓，再到全息像素，科技树让你逐步看清鱼群。图鉴记录遇见过的物种和色型，收藏仓则留着那些已经有名字的鱼。

<table>
  <tr>
    <td width="50%" align="center"><img src="docs/media/research.jpg" alt="遗忘内存池局域网控制台的科技树，带前置节点与连接线。"><br><b>科技树</b><br><sub>沿连线查看成像、设备和席位升级</sub></td>
    <td width="50%" align="center"><img src="docs/media/atlas.jpg" alt="遗忘内存池鱼类图鉴，显示彩色物种卡和词条筛选。"><br><b>图鉴</b><br><sub>按水域、偏好与稀有度筛选</sub></td>
  </tr>
</table>

配好小智 AI 后，还可以对着设备说「神奇海螺」。接上只读鱼缸工具，它会先查鱼缸，再回答鱼群或游戏进度相关的问题。

## 第一次打开鱼缸

1. 下载并解压发布包，打开 `START-HERE.html`。安装已在 HoloCubic 原厂系统 **1.213** 验证。
2. 将包里的 `pool` 放到 SD 卡的 `apps/`。也可以通过原厂 DevTools 安装。已有 **1.0.0** 或 **0.25.14** 存档时，先备份并沿用旧版目录。
3. 在启动器打开「遗忘内存池」。前倾设备约一秒，状态页会给出局域网控制台的网址和二维码。

[安装注意事项](docs/INSTALL.md) · [复制 agent 部署提示词](docs/AGENT-DEPLOY.md)

## 源码和许可

`firmware/core` 包含游戏与渲染，`firmware/host` 对接 HoloCubic，`device/pool` 包含 Lua 应用和局域网界面。`assets` 收录美术和生成脚本，`training` 提供唤醒模型训练代码。

原创代码按 GPL-3.0 开放。第三方字体和二维码组件保留各自的许可。 [源码构建](docs/BUILD.md) · [GPL-3.0](LICENSE) · [第三方组件说明](NOTICE.md)
