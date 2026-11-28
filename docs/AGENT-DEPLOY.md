# HoloCubic 局域网安装提示词

把下面整段复制给 WorkBuddy。只需填写 HoloCubic 的 IP。电脑与设备需要在同一局域网。

```text
请通过该 IP 自动下载、安装并启动《遗忘内存池》1.0.0。IP 是我提供的唯一输入。

设备 IP：[填 HoloCubic 的 IP]

1. 下载并解压 https://github.com/orange-sy/LegacyMemoryPool/releases/download/v1.0.0/LegacyMemoryPool-HoloCubic-1.0.0.zip，取里面的 pool/。下列设备接口均使用我填写的 IP。用 GET /api/system/state 看当前应用，用 GET /api/system/fs/list?path=%2Fsd%2Fapps 看应用目录。首次安装用 pool，已有 pool 或 pool-collection 就沿用原目录。如果两者都在，优先沿用当前运行的鱼缸目录，无法确定时停止写入并说明情况。

2. 重装或升级时，如果目标鱼缸正在运行，用 POST /api/system/exit 让它正常退出。通过 GET /api/system/fs/file?path=... 下载已有的 pool-collection-save-*、pool-save-*、pool-labels-*、pool-timezone.txt 和 pool-level.dat 到电脑备份。首次安装跳过退出和备份。

3. 用 POST /api/system/fs/mkdir?path=... 建所需目录，用 PUT /api/system/fs/upload?path=... 把包里的程序文件以原始二进制传到 /sd/apps/ 下的目标游戏目录。保留子目录结构，path 做 URL 编码。文件接口不可用时，用同一 IP 的 /devtools/ 文件管理器。以各次上传的成功响应为准，只重试失败的文件。

4. 用 POST /devtools/api/apps/rescan 刷新应用列表，再用 POST /api/system/launch?id=... 启动，id 用第 1 步确定的目录名。应用启动后读 /<目录名>/api/info，确认 version 为 1.0.0。汇报安装路径、版本和备份位置。遇到设备离线、SD 卡错误、备份失败或接口无法继续时，指出具体失败的步骤。

这次只安装鱼缸。小智绑定、语音补丁和电脑应用桥接按我另外提出的需求处理。
```

遇到报错可看 [安装与恢复](https://github.com/orange-sy/LegacyMemoryPool/blob/main/docs/INSTALL.md)。 [HoloCubic 原厂 DevTools](https://github.com/clocteck/holocubic-apps#ip--devtools-usage)
