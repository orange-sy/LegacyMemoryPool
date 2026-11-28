# 给 agent 的 HoloCubic 部署提示词

将下方整段复制给可操作本机文件或浏览器的 agent。把方括号内的信息换成自己的资料。用 SD 卡读卡器时可只填写盘符。用局域网安装时填写 HoloCubic 状态页或系统设置里看到的 IP。

```text
请在我指定的 HoloCubic 上部署《遗忘内存池》1.0.0，并核对安装结果。

发布页 https://github.com/orange-sy/LegacyMemoryPool/releases/tag/v1.0.0
安装包 LegacyMemoryPool-HoloCubic-1.0.0.zip
我的设备 IP [设备 IP 或留空]
SD 卡盘符或挂载路径 [盘符或路径，使用读卡器时填写]

1. 下载上述发布包和同一发布页的 SHA256SUMS.txt，逐字对照安装包的 SHA-256。先在电脑的临时目录解压并打开 START-HERE.html。检查 pool/app.info 的版本为 1.0.0，且包含 main.lua、main.png、modules/pool.so、modules/popup.bin、web/index.html。只解压到预定目录内，拒绝绝对路径、上溯路径及符号链接。校验不一致就停止部署。

2. 仅识别我提供的 IP 或挂载路径。检查目标确实是 HoloCubic 的 SD 卡，原厂 Lua 应用和原生模块受支持，SD 卡可正常读取。先列出应用目录，确认是首次安装还是升级。如果检测出两个鱼缸目录或设备身份不清楚，先记录可见状态，等我确认目标。只安装鱼缸应用，保持系统固件、分区、其他应用、Wi-Fi 和小智账号设置原样。

3. 升级时先记录旧版号。在网页可用的情况下先导出游戏 JSON，并退出旧版。把原鱼缸目录完整备份到电脑，记录备份路径，确认双轮换存档和命名文件都已备份。已有目录叫 pool 或 pool-collection 时保留其原名。若无法退出运行中的游戏或完成备份，先停止写入，告诉我阻碍。首次安装用 apps/pool。

4. 只复制包内 pool/ 的内容，保留子目录层级。同名程序文件可以依安装包替换，存档、标签、时区和校准文件需要保留。读卡器目标是 SD 卡的 apps/。局域网目标是 /sd/apps/，可用官方 /devtools/ 文件管理器。原厂固件提供文件接口时，先用 GET /api/system/fs/list?path=/sd/apps 检查，再用 POST /api/system/fs/mkdir?path=... 建目录，用 PUT /api/system/fs/upload?path=... 上传原始二进制。查询参数需要 URL 编码。上传只限目标应用目录，app.info 最后写入。接口不支持时使用读卡器或告诉我需要配合的操作。遇到 SD card error 时停止写入。不要格式化、烧写 Flash 或递归删除原应用。

5. 按文件清单核对写入结果。读卡器可以逐文件对照 SHA-256。局域网可以根据上传返回值或 stat 核对字节数，并读取 app.info 确认版本。重新扫描应用，启动「遗忘内存池」，确认前台鱼群持续刷新。打开状态页显示的局域网地址，确认网页能载入，鱼缸地址下的 api/info 返回 1.0.0。升级时查注册鱼、仓库和研究能否正常读取。需要实体按键或看屏幕时，明确告诉我操作，按实际结果验收。

6. 默认先交付可玩的鱼缸。只有我明确要求配置小智时，再按随包说明安装适配补丁或 MCP，使用我自己的小智账号完成绑定。配对码和令牌只交由我在本机使用。

7. 最后告诉我安装目录、前后版本、备份位置、校验结果和仍需确认的事项。如果升级后无法启动，记录错误，再使用第 3 步的完整备份回退鱼缸应用。保留已有数据，重启或回退后再次核对实际状态。
```

补充阅读 [安装与恢复](INSTALL.md) 和包内 `START-HERE.html`。 [HoloCubic 原厂 DevTools](https://github.com/clocteck/holocubic-apps#ip--devtools-usage)
