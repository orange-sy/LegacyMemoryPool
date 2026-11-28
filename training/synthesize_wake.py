"""Generate offline Mandarin clips for training and testing the HoloCubic wake word."""
import argparse
import json
import wave
from pathlib import Path
import numpy as np

WAKE = "神奇海螺"
CLOSE = [
    "神奇海岛", "神奇海浪", "神奇海龙", "神奇海洋", "神奇小螺", "神奇骇客",
    "神奇了吧", "神奇欢乐", "稀奇海螺", "神奇开了", "神奇彩螺", "神奇好了",
    "海螺", "彩色海螺", "一只海螺", "海螺来了", "海螺你好", "想起海螺",
    "神奇", "海螺是怎么长大的", "我们在海边看日落", "你好小智",
]
OTHER = [
    "鱼缸里谁最饿", "今天是什么天气", "给小鱼投喂", "快藏到草丛里面",
    "图鉴页面在哪里", "打开客厅的灯", "看看现在几点了", "电脑已经关机了",
    "把过滤器打开", "网线连接失败", "这个装置真漂亮", "蓝色的小鱼游过来",
    "水温变化了没有", "海边晚上很冷", "撤下第二条鱼", "声音太小了",
    "水面有一点波浪", "该休息了", "先聊到这里", "这是普通的说话声音",
    "沙发旁边有一盆花", "把文件夹打开", "正在播放音乐", "今天回家有一点晚",
    "它穿过一条很长的隧道", "要不要吃饭", "保持安静", "窗帘需要洗一下",
]
FOLLOW = ["今天谁最饿", "现在几点", "哪条鱼最少见", "水温多少度"]

def pinyin_ids(voice, text):
    from pypinyin import Style, lazy_pinyin
    ids = voice.config.phoneme_id_map
    initials = ("zh","ch","sh","b","p","m","f","d","t","n","l","g","k","h","j","q",
                "x","r","z","c","s","y","w")
    sequence = list(ids["^"])
    for syllable in lazy_pinyin(text, style=Style.TONE3, neutral_tone_with_five=True):
        body, tone = syllable[:-1], syllable[-1:]
        initial = next((initial for initial in initials if body.startswith(initial)), "")
        final = body[len(initial):].replace("ü", "v")
        if tone not in ("1","2","3","4","5"):
            if syllable in ids:
                sequence.extend(ids[syllable])
                sequence.extend(ids["_"])
            continue
        if final not in ids and initial in ("j","q","x","y") and final.startswith("u"):
            final = "v" + final[1:]
        if final not in ids:
            raise ValueError((syllable,initial,final))
        for phoneme in (initial or "Ø",final,tone,"_"):
            sequence.extend(ids[phoneme])
    sequence.extend(ids["$"])
    return sequence

def synthesize(voice, text, speed):
    from piper import SynthesisConfig
    config = SynthesisConfig(length_scale=speed)
    if voice.config.phoneme_type.value == "pinyin":
        clip = voice.phoneme_ids_to_audio(pinyin_ids(voice,text),config).flatten()
    else:
        clip = np.concatenate([chunk.audio_float_array for chunk in voice.synthesize(text,config)])
    clip = clip / max(float(np.max(np.abs(clip))), 0.001) * .88
    rate = voice.config.sample_rate
    return np.interp(np.arange(round(len(clip)*16000/rate))*rate/16000,np.arange(len(clip)),clip)

def write(path,pcm):
    with wave.open(str(path),"wb") as wav:
        wav.setparams((1,2,16000,0,"NONE","not compressed"))
        wav.writeframes((np.clip(pcm,-1,1)*32767).astype("<i2").tobytes())

def main():
    from piper import PiperVoice
    args = argparse.ArgumentParser()
    args.add_argument("voices",type=Path)
    args.add_argument("output",type=Path)
    args.add_argument("--sapi-manifest",type=Path)
    opt = args.parse_args()
    if opt.sapi_manifest:
        spec = [("wake",WAKE,rate) for rate in (-3,-2,0,1,2)]
        spec.extend(("follow",WAKE+"，"+text,0) for text in FOLLOW)
        spec.extend(("close",text,0) for text in CLOSE)
        spec.extend(("other",text,0) for text in OTHER)
        opt.sapi_manifest.write_text(json.dumps(spec,ensure_ascii=False),encoding="utf-8")

    opt.output.mkdir(parents=True,exist_ok=True)
    for model in sorted(opt.voices.glob("*.onnx")):
        folder = opt.output/model.stem
        folder.mkdir(exist_ok=True)
        voice = PiperVoice.load(model)
        for i, (category, text, rate) in enumerate(
            [("wake",WAKE,speed) for speed in (.82,.9,1,1.1,1.2)]
            + [("follow",WAKE+"，"+item,1.) for item in FOLLOW]
            + [("close",phrase,1.) for phrase in CLOSE]
            + [("other",phrase,1.) for phrase in OTHER]
        ):
            path=folder/f"{category}-{i:02}.wav"
            if not path.exists():
                write(path,synthesize(voice,text,rate))
        print(model.stem,len(list(folder.glob("*.wav"))),"clips",flush=True)

if __name__=="__main__":
    main()