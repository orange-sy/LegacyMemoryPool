"""Build local Mandarin neural-TTS samples at the measured device microphone level."""
import argparse
import json
from pathlib import Path

import numpy as np
import onnxruntime as ort
from misaki.zh import ZHG2P

from synthesize_wake import CLOSE, FOLLOW, OTHER, WAKE, write
from train_wake import read_pcm

RATE = 16000
CATEGORIES = [
    ("wake", WAKE, rate) for rate in (.88,.95,1.,1.10,1.18)
] + [("follow", WAKE+"，"+question, 1.) for question in FOLLOW] + [
    ("close", phrase, 1.) for phrase in CLOSE
] + [("other",phrase,1.) for phrase in OTHER]


def dbfs(value):
    return float(20*np.log10(max(float(value),1e-8)))


def levels(manifest):
    speech, floor = [], []
    for row in manifest:
        if row["split"] != "train":
            continue
        pcm = read_pcm(Path(row["path"]))
        for start,end in row["wake"]:
            speech.append(dbfs(np.std(pcm[round(start*RATE):round(end*RATE)])))
        for start,end in row["quiet"]:
            clip=pcm[round(start*RATE):round(end*RATE)]
            frames=clip[:len(clip)//320*320].reshape(-1,320)
            if len(frames):
                floor.extend(dbfs(rms) for rms in np.std(frames,axis=1))
    if not speech or not floor:
        raise ValueError("Need voiced and quiet reference intervals from training recordings")
    return float(np.median(speech)),float(np.median(floor))


def match_audio(audio, speech_db, background_db, rng):
    position=np.arange(0,len(audio),24000/RATE)
    waves=np.interp(position,np.arange(len(audio)),audio)
    span = len(waves)//160
    framed=waves[:span*160].reshape(-1,160)
    energy=np.std(framed,axis=1)
    active=np.flatnonzero(energy>energy.max()*.049)
    if len(active)<20:
        raise ValueError("The synthesizer produced too little speech")
    waves=waves[int(active[0])*160:(int(active[-1])+1)*160]
    waves=np.convolve(waves,[.18,.64,.18],mode="same")
    reflection=int(rng.integers(140,400))
    waves[reflection:]+=waves[:-reflection]*rng.uniform(.04,.15)
    target=10**((speech_db+rng.uniform(-2.,2.))/20)
    waves*=target/max(float(np.std(waves)),1e-7)
    onsets=(int(rng.integers(2600,4900)),int(rng.integers(2400,4800)))
    result=np.pad(waves,onsets)
    background=rng.normal(size=len(result))
    background=np.convolve(background,[.33,.62,.33],mode="same")
    floor=10**((background_db+rng.uniform(-2.,2.))/20)
    result+=background*(floor/max(float(np.std(background)),1e-7))
    return result,dbfs(target)


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("manifest",type=Path)
    cli.add_argument("models",type=Path,help="Directory with Kokoro Mandarin ONNX, voices and vocabulary")
    cli.add_argument("output",type=Path)
    cli.add_argument("--near-misses",type=Path,help="JSON with disjoint train and blind phrases")
    args=cli.parse_args()
    categories=CATEGORIES
    if args.near_misses:
        phrases=json.loads(args.near_misses.read_text(encoding="utf-8"))
        if set(phrases["train"]) & set(phrases["blind"]):
            raise ValueError("Training and blind phrases must be disjoint")
        categories=[(group,text,(.94,1.0,1.08)[i%3])
                    for group in ("train","blind") for i,text in enumerate(phrases[group])]
    source=json.loads(args.manifest.read_text(encoding="utf-8"))
    voice_level,noise_level=levels(source)
    model_config=ort.SessionOptions()
    model_config.intra_op_num_threads=4
    model_config.inter_op_num_threads=1
    session=ort.InferenceSession(str(args.models/"kokoro-v1.1-zh.onnx"),model_config,
                                 providers=["CPUExecutionProvider"])
    ids=json.loads((args.models/"kokoro-zh.config.json").read_text(encoding="utf-8"))["vocab"]
    speakers=np.load(args.models/"voices-v1.1-zh.bin")
    female=sorted(v for v in speakers.files if v.startswith("zf_"))
    male=sorted(v for v in speakers.files if v.startswith("zm_"))
    voices=[female[0],female[7],male[0],male[5]]
    phonemize=ZHG2P(version="1.1")
    rng=np.random.default_rng(1326)
    stats=[]
    for speaker in voices:
        group=args.output/("kokoro-"+speaker)
        group.mkdir(parents=True,exist_ok=True)
        style=speakers[speaker]
        for index,(label,phrase,speed) in enumerate(categories):
            phonemes,_=phonemize(phrase)
            tokens=[ids[p] for p in phonemes if p in ids]
            waveform=session.run(None,{
                "input_ids":np.asarray([[0,*tokens,0]],dtype=np.int64),
                "style":style[len(tokens)-1],"speed":np.asarray([speed],dtype=np.float32),
            })[0].reshape(-1)
            audio,level=match_audio(waveform,voice_level,noise_level,rng)
            write(group/f"{label}-{index:02}.wav",audio)
            stats.append(level)
        print(speaker,len(categories),flush=True)
    summary={"speakers":voices,"samples":len(stats),"reference_speech_dbfs":round(voice_level,2),
             "reference_background_dbfs":round(noise_level,2),"held_voice":voices[-1],
             "synthetic_speech_dbfs":[round(min(stats),2),round(max(stats),2)]}
    print(json.dumps(summary),flush=True)
    (args.output/"level-report.json").write_text(json.dumps(summary,indent=2)+"\n",encoding="utf-8")


if __name__=="__main__":
    main()
