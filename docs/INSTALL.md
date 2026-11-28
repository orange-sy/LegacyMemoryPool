# HoloCubic 安装与恢复

遗忘内存池 1.0.0 作为 SD 卡应用安装。已验证设备运行 HoloCubic 原厂系统 1.213，旧档升级已在 0.25.14 上验证。需要可读写的 SD 卡，使用局域网管理时，电脑或手机与设备需要能互相访问。正在使用其他固件时，请先确认它能加载原厂 Lua 应用和原生模块。

## 下载安装

1. 从 [v1.0.0 发布页](https://github.com/orange-sy/LegacyMemoryPool/releases/tag/v1.0.0) 下载 `LegacyMemoryPool-HoloCubic-1.0.0.zip` 和 `SHA256SUMS.txt`，在电脑核对哈希后解压。Windows 可用 `Get-FileHash .\LegacyMemoryPool-HoloCubic-1.0.0.zip -Algorithm SHA256`。
2. 首次安装时，把解压目录中的 `pool` 放入 SD 卡根目录的 `apps/`。升级时先退出鱼缸、导出存档，并备份设备原有的整个鱼缸目录。将包中 `pool/` 的内容合并到原目录，保留已有的目录名 `pool` 或 `pool-collection`，以及旧存档和设置。
3. 读卡器方式下，关机取卡，复制完成后安全弹出再开机。局域网方式下，用设备 IP 打开 `/devtools/`，通过文件管理器上传，保留 `modules/`、`web/`、`mcp/` 和 `licenses/` 的层级。核对 `app.info`、`main.lua` 与 `main.png` 平级，`modules/pool.so` 位于应用目录下。
4. 回到原厂启动器，重新扫描应用并打开「遗忘内存池」。鱼群游动后，将设备前倾约一秒打开状态页，用显示的地址或二维码打开网页。同一局域网中，启动成功后可访问鱼缸地址下的 `api/info`，应看到 `"version":"1.0.0"`。

完整的首次安装、旧档升级和小智配置见安装包里的 `START-HERE.html`。通过浏览器自动部署时可参考原厂文件接口。 [HoloCubic DevTools 官方文档](https://github.com/clocteck/holocubic-apps#ip--devtools-usage)

## 保留旧档与回退

- 游戏运行时先用旧版网页「更多 → 设置 → 存档管理 → 导出存档」保存 JSON，随后退出鱼缸。备份原应用目录，包含存在的 `pool-collection-save-0`、`pool-collection-save-1`、`pool-labels-0`、`pool-labels-1`、`pool-timezone.txt` 和 `pool-level.dat`。
- 升级后核对注册鱼、自定义名称、仓库和研究进度。看到空鱼缸时优先检查当前打开的是哪个应用目录。需要用 JSON 恢复时，确认导入会替换新版当前进度。
- 回退请先退出新版，再恢复升级前完整备份中的旧版程序和对应存档。保留升级后的备份，便于后来重新尝试迁移。

## 常见现象

| 现象 | 处理 |
| --- | --- |
| `SD card error` | 先停止写入。关机后重插 SD 卡，或用读卡器确认它能读取。保留卡上原有数据后再查错。 |
| 启动器没有图标 | 检查 `apps/pool/app.info` 层级，确认没有多套一层 ZIP 外目录，再重新扫描。 |
| 黑屏或 `lua start fail` | 记录报错，核对 `modules/pool.so`、`modules/popup.bin` 和原厂系统版本。尝试从启动器正常退出，再重启和打开。仍失败时使用安装前备份回退。 |
| 浏览器进不去 | 保持鱼缸前台运行，使用状态页显示的最新完整 HTTP 地址。检查 Wi-Fi 是否启用了客户端隔离。 |
| 小智按钮问答能用，唤醒无效 | 检查是否使用原厂小智服务 1.4.1 的相应补丁，以及小智服务设置中是否还启用后台唤醒。 |

## 可选的小智 AI

先从 HoloCubic 原厂应用商店安装「小智服务」，在鱼缸网页的海螺引导页完成自有账号绑定。普通按钮问答通过后，可按 `START-HERE.html` 安装 1.4.1 兼容补丁，启用本地唤醒和约四秒静默退出。只读鱼缸查询和电脑应用桥接都可按需安装。电脑桥接需单独配置并在海螺复述后明确确认，配对文件和访问令牌留在各自设备上。
