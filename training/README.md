# 神奇海螺唤醒模型

本目录生成 16 kHz 单声道语料并训练关键词分类器。设备加载 8 位权重，使用本地麦克风运行。训练中的短词「海螺」作为相近的非唤醒词。

把 Piper 普通话声线的 ONNX 文件及同名 JSON 配置放进训练工作目录。当前以 huayan-x_low、chaowen-medium 和本机普通话 SAPI 声线训练，xiao_ya-medium 整个声线留给测试。已发布模型的指标见项目台账。[Piper 声线仓库](https://huggingface.co/rhasspy/piper-voices/tree/main/zh/zh_CN)

在工作区根目录执行，训练环境需要 numpy、piper-tts、pypinyin，SAPI 生成需要 Windows 安装的普通话语音。

~~~powershell
python training/synthesize_wake.py .\models .\clips --sapi-manifest .\sapi-seed.json
powershell.exe -NoProfile -File .\training\synthesize_sapi_seed.ps1 -Manifest .\sapi-seed.json -Output .\clips
python training/train_wake.py .\clips .\wake.bin
~~~

训练会输出二进制模型和测试摘要。实测合格的候选可复制到 device/pool/wake.bin 并重新构建 SD 包。模型和匹配器的频带、窗长、网络维度与文件版本需要一致。原始录音和合成语料留在训练目录。
## 用板载录音微调

在「海螺 → 麦克风测试」下载每段 WAV。分到三个文件夹，wake 收录单说「神奇海螺」，follow 收录唤醒词紧接问题，negative 收录普通说话和近音词。每类建议录四段，包含平常距离和稍远距离。每段只含一个样本，说话时留出少量前后空白。最后一段 WAV 按文件名排序留作独立测试。相同录音不能跨组使用。

~~~powershell
python training/adapt_wake.py .\recordings .\clips .\device\pool\wake.bin .\candidate.bin
~~~

训练脚本保留合成语料，按板载录音的实际电平和噪声微调。输出候选和报告，用同一批留出录音并列检查原模型与候选的漏检及误触。工作目录中的 WAV 只参与本地训练，设备只需要模型文件。

## 用实录电平配平神经合成语音

中文神经合成使用 Kokoro v1.1 中文 ONNX、同版声线文件及词表。Misaki 需要支持中文 1.1 前端。原始录音通过本地标注清单引用，每条包含 path、split、group、wake、quiet 和 normal，时间段用秒表示。清单和原始录音放在训练工作区。

~~~powershell
python training/matched_neural_wake.py .\annotations.json .\models .\matched-clips
python training/fit_matched_wake.py .\annotations.json .\matched-clips .\clips .\device\pool\wake.bin .\candidate.bin
~~~

只从训练组测量唤醒词电平和安静段底噪，合成声线按测量值配平。独立测试包含完整真人录音、词段、无唤醒的片段和一组未参与训练的合成声线。设备包只含训练后的模型。[Kokoro v1.1 中文模型](https://huggingface.co/hexgrad/Kokoro-82M-v1.1-zh) · [Misaki](https://github.com/hexgrad/misaki)

## 咳嗽和近音全词回归

使用 `wake_suffix_negatives.json` 生成结尾为「海螺」的难负样本。未截断的真人唤醒录音用来保留正常触发，去掉前半段的版本用来校准全词拒识。咳嗽、喷嚏、呼吸和拍手样本取自 ESC-50，转成 16 kHz 单声道后按板载录音的电平配平。按数据集折号区分训练、校准和回归，设备只包含量化权重。[ESC-50 数据集](https://github.com/karolpiczak/ESC-50)

以更新前的 `wake.bin` 作为基线。0.25.12 采用第三轮全权重与 3.45 的量化分数门槛。

~~~powershell
python training/refine_wake_rejection.py annotations.json matched-clips suffix-clips near-clips esc50-matched clips baseline.bin candidate.bin --calibrated-round 3 --calibrated-cutoff 3.45
~~~

## 板载唤醒复核

0.25.13 增加第二个 KWS1 模型。两个模型复用同一个时间窗口的频谱特征，只有主模型命中才计算复核分数。安装包的模型文件按主模型、复核模型的顺序存放两组权重。

~~~powershell
python training/fit_wake_confirmation.py annotations.json matched-clips suffix-clips near-clips esc50-matched clips primary-0.25.12.bin candidate.bin recorded-nonwake-1.wav recorded-nonwake-2.wav recorded-nonwake-3.wav
~~~

传入板载麦克风录下的 16 kHz 单声道 PCM WAV。用于测量实际误触的留出录音应排除在训练参数之外。每次训练后用原生流式识别器回放独立的完整唤醒词、近音词和咳嗽，用 `--confirmation-cutoff` 校准复核门槛。录音仅在本地训练环境使用。
