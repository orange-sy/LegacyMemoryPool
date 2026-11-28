# 从源码构建 1.0.1

HoloCubic 的入口是 `device/pool/main.lua`，浏览器代码位于 `device/pool/web`。`device/build.ps1` 将 C++ 核心和厂商 ABI 适配编译为 ESP32-S3 的 `pool.so`，再打成 SD 卡应用 ZIP 和可直接分发的安装包。字体、图鉴和模型的生成输入随源码提供。现成的量化唤醒权重可直接参与构建。

## Windows 构建环境

1. 安装 PowerShell、Python 3.11 或更高版本。构建设备用的 Xtensa ESP32-S3 GCC 可以从 PlatformIO 获取。构建目录默认指向 `$env:USERPROFILE/.platformio/packages/toolchain-xtensa-esp32s3/bin`，目录里应有 `xtensa-esp32s3-elf-g++.exe`、`xtensa-esp32s3-elf-strip.exe`、`xtensa-esp32s3-elf-nm.exe`。
2. 在仓库根目录运行以下命令。若工具链在其他路径，用 `-ToolDir` 传入自己的 `bin` 目录。

   ```powershell
   .\device\build.ps1
   ```

3. 查看 `release/LegacyMemoryPool-SD.zip`、`release/LegacyMemoryPool-HoloCubic-1.0.1.zip` 和 `release/SHA256SUMS.txt`。分发包带离线安装说明、agent 提示词和可选小智补丁。请按 [安装说明](INSTALL.md) 到设备上验收。

## 修改资源与唤醒模型

- `assets/` 中有鱼种、研究、栖地、字体和图标的生成输入与脚本。主页局域网静态文件随游戏部署，游戏界面不依靠公开网站托管。
- [训练指南](../training/README.md)描述训练、近音负样本和设备核验方法。基于自己的录音训练时，保留独立测试样本。仓库里的默认模型已经随发行包提供。
- `checks/` 提供底栖、三态、陆续到访、小智接口和音频的回归入口。实机姿态、板麦和卡启动仍需要在对应 HoloCubic 上核对。
