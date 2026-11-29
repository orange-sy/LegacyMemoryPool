# HoloCubic 局域网安装提示词

把下面整段复制给 WorkBuddy。只填写 HoloCubic 的 IP，电脑与设备需要在同一局域网。

```text
请一次完成《遗忘内存池》1.0.5 的局域网安装和启动。IP 是我提供的唯一输入。能使用终端时，把以下步骤放进同一个脚本，执行一轮。只在阶段完成或发生错误时汇报。

设备 IP：[填 HoloCubic 的 IP]

1. 下载并解压一次官方安装包，取里面的 pool/。下载地址为 https://github.com/orange-sy/LegacyMemoryPool/releases/download/v1.0.5/LegacyMemoryPool-HoloCubic-1.0.5.zip 。以下设备接口都使用给定的 IP。GET /api/system/state 和 GET /api/system/fs/list?path=%2Fsd%2Fapps 各调用一次，分别用于判断当前应用和选择目标目录。首次安装用 pool，已有 pool 或 pool-collection 就沿用原目录。两个都存在时，沿用当前运行的鱼缸目录。无法判断时报告冲突并结束。

2. 重装或升级时，目标鱼缸正在运行才用 POST /api/system/exit 退出一次，稍等退出完成。列出目标目录一次，再用 GET /api/system/fs/file?path=... 下载其中已有的 pool-collection-save-*、pool-save-*、pool-labels-*、pool-timezone.txt、pool-level.dat 和 pool-wake-enabled.txt 到电脑备份。首次安装直接进入上传。

3. 用 POST /api/system/fs/mkdir?path=... 建所需目录，返回目录已存在时直接继续。用 PUT /api/system/fs/upload?path=... 将包内文件以原始二进制传到 /sd/apps/ 下的目标应用目录。保留子目录结构，path 做 URL 编码。上传成功就传下一个文件，失败的文件最多重试一次。仅在固件文件接口不受支持时切换一次到同一 IP 的 /devtools/ 文件管理器，从尚未成功的文件继续。

4. 调用一次 POST /devtools/api/apps/rescan，再调用一次 POST /api/system/launch?id=...，id 使用目标目录名。等待约三秒后 GET /<目录名>/api/info 一次。仅当启动中暂时无响应或未返回版本时，等待约四秒后再查一次。返回 version 为 1.0.5 时，立即结束安装并汇报安装路径、版本和备份位置。

执行边界：以上就是完整流程。直接使用官方 ZIP 和上传接口的成功响应，跳过哈希、逐文件 stat、上传后回读、重复列表和额外的验收轮次。设备离线、SD 卡错误、备份失败、重试后仍失败或版本不符时，汇报失败步骤并结束，别重跑整套安装。写入范围限于目标鱼缸目录。

随成功结果附上用法。鱼缸里后倾约一秒打开海螺，对话中前倾或后倾约一秒返回鱼缸，实体 Home 键退出游戏。网页「海螺 → 语音唤醒」可开关唤醒词。挂机和三级离线采样速度比 1.0.1 翻倍，离线单次上限为 32、64、128 份。只需告知这些用法，安装时无需操作它们。
```

遇到报错可看 [安装与恢复](https://github.com/orange-sy/LegacyMemoryPool/blob/main/docs/INSTALL.md)。 [HoloCubic 原厂 DevTools](https://github.com/clocteck/holocubic-apps#ip--devtools-usage)
