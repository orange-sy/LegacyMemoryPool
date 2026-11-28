"""Train and export the small HoloCubic Mandarin keyword classifier."""
import argparse
import json
import struct
import wave
from pathlib import Path
import numpy as np

EDGES=(3,5,7,9,11,14,17,20,24,28,33,39,46,54,63,74,86,99,113,127)
BANDS=len(EDGES)-2
BUCKETS=12
HIDDEN=24
WINDOWS=(29,35,42,50,59,69,81)
FRAME=256
HOP=160
HANN=np.hanning(FRAME).astype("float32")
BINS=np.arange(129)
MEL=np.stack([np.maximum(0,np.minimum((BINS-lo)/(mid-lo),(hi-BINS)/(hi-mid)))
              for lo,mid,hi in zip(EDGES,EDGES[1:],EDGES[2:])],axis=1).astype("float32")

def read_pcm(path):
    with wave.open(str(path),"rb") as wav:
        if (wav.getframerate(),wav.getnchannels(),wav.getsampwidth())!=(16000,1,2):
            raise ValueError(f"Need mono 16 kHz PCM WAV: {path.name}")
        return np.frombuffer(wav.readframes(wav.getnframes()),dtype="<i2").astype("float32")/32768

def samples(path):
    audio=read_pcm(path)
    frames=np.pad(audio,(0,160-len(audio)%160)).reshape(-1,160)
    energy=np.mean(frames*frames,axis=1)
    active=np.flatnonzero(energy>max(float(energy.max())*.012,.000012))
    return audio[max(0,int(active[0])-2)*160:(int(active[-1])+3)*160] if len(active) else audio

def features(audio):
    if len(audio)%2:
        audio=audio[:-1]
    down=(audio[0::2]+audio[1::2])*.5
    padded=np.pad(down,(FRAME-HOP,0))
    windows=np.lib.stride_tricks.sliding_window_view(padded,FRAME)[::HOP]
    spectrum=np.fft.rfft(windows*HANN,axis=1)
    mel=np.abs(spectrum)**2 @ MEL + .0001
    return np.maximum(-2., (np.log2(mel)-np.log2(mel.max(1,keepdims=True)))/8).astype("float32")

def pool(frames,start,end):
    boundaries=np.linspace(start,end,BUCKETS+1,dtype=int)
    return np.concatenate([frames[lo:hi].mean(0) for lo,hi in zip(boundaries,boundaries[1:])])

def change_speed(audio,speed):
    return np.interp(np.arange(0,len(audio),speed),np.arange(len(audio)),audio).astype("float32")

def augment(audio,rng):
    audio=change_speed(audio,rng.uniform(.82,1.21))
    gain=rng.uniform(.16,.83)
    damp=rng.uniform(0,.7)
    audio=(audio+damp*np.r_[0,audio[:-1]])*gain/(1+damp)
    echo=int(rng.uniform(.012,.063)*16000)
    if echo<len(audio):
        audio[echo:]=audio[echo:]+.2*audio[:-echo]
    pad_before=int(rng.integers(240,1440))
    pad_after=int(rng.integers(160,1600))
    audio=np.pad(audio,(pad_before,pad_after))
    noise=rng.normal(0,rng.uniform(.0007,.018),len(audio))
    audio=audio+noise+.32*np.r_[0,noise[:-1]]
    return np.clip(audio,-1.,1.).astype("float32")

def training_data(root,held,seed,transform=augment):
    rng=np.random.default_rng(seed)
    entries=[]
    for voice in sorted(root.iterdir()):
        if not voice.is_dir() or voice.name==held:
            continue
        for path in sorted(voice.glob("*.wav")):
            if path.name.startswith("follow"):
                continue
            clip=samples(path)
            positive=path.name.startswith("wake")
            for _ in range(70 if positive else 20):
                frames=features(transform(clip,rng))
                if positive:
                    for width in sorted(WINDOWS,key=lambda w:abs(w-len(frames)))[:2]:
                        before=int(rng.integers(0,3))
                        trim=max(0,len(frames)-width)
                        from_frame=max(0,trim//2 + int(rng.integers(-2,3)))
                        segment=frames[from_frame:from_frame+width]
                        missing=max(0,width-len(segment))
                        before=min(missing,before)
                        segment=np.pad(segment,((before,missing-before),(0,0)),mode="edge")
                        entries.append((pool(segment,0,width),1.))
                else:
                    width=int(rng.choice(WINDOWS))
                    if len(frames)<width:
                        extra=width-len(frames)
                        left=int(rng.integers(0,extra+1))
                        frames=np.pad(frames,((left,extra-left),(0,0)),mode="edge")
                    start=int(rng.integers(0,len(frames)-width+1))
                    entries.append((pool(frames,start,start+width),0.))
    return np.stack([entry[0] for entry in entries]),np.asarray([entry[1] for entry in entries],dtype="float32")

def fit(inputs,labels,seed,params=None,steps=1700):
    rng=np.random.default_rng(seed)
    weights1=rng.normal(0,.07,(HIDDEN,inputs.shape[1])).astype("float32")
    bias1=np.zeros(HIDDEN,dtype="float32")
    weights2=rng.normal(0,.17,HIDDEN).astype("float32")
    bias2=np.zeros(1,dtype="float32")
    positive=np.flatnonzero(labels==1)
    negative=np.flatnonzero(labels==0)
    params=(weights1,bias1,weights2,bias2) if params is None else params
    weights1,bias1,weights2,bias2=params
    means=[np.zeros_like(p) for p in params]
    squares=[np.zeros_like(p) for p in params]
    for step in range(steps):
        ids=np.r_[rng.choice(positive,32),rng.choice(negative,64)]
        x,y=inputs[ids],labels[ids]
        hidden=x @ weights1.T+bias1
        activation=np.maximum(hidden,0)
        logit=activation @ weights2+bias2
        error=(1/(1+np.exp(-np.clip(logit,-25,25)))-y)/len(y)
        grad1=error[:,None]*weights2[None,:]*(hidden>0)
        gradients=(grad1.T @ x+.0001*weights1,grad1.sum(0),
                   activation.T @ error+.0001*weights2,np.array([error.sum()]))
        for p,mu,var,g in zip(params,means,squares,gradients):
            mu*=.9
            mu+=.1*g
            var*=.999
            var+=.001*g*g
            p-=.0015*(mu/(1-.9**(step+1)))/(np.sqrt(var/(1-.999**(step+1)))+1e-7)
    return params

def quantize(weights):
    factor=float(np.max(np.abs(weights))/127.)
    values=np.round(weights/factor).clip(-127,127).astype("int8")
    return factor,values

def load_model(path):
    blob=path.read_bytes()
    header=16+4*(HIDDEN+1)
    width=BANDS*BUCKETS
    if len(blob)!=header+HIDDEN*(width+1) or blob[:4]!=b"KWS1":
        raise ValueError(f"Invalid KWS1 model: {path.name}")
    cutoff,s1,s2=struct.unpack_from("<fff",blob,4)
    bias=np.frombuffer(blob,"<f4",HIDDEN+1,16).copy()
    weights=np.frombuffer(blob,"i1",offset=header).astype("float32")
    return cutoff,(weights[:HIDDEN*width].reshape(HIDDEN,width)*s1,bias[:HIDDEN],
                   weights[-HIDDEN:]*s2,bias[-1:])

def write_model(path,threshold,w1,b1,w2,b2):
    s1,q1=quantize(w1)
    s2,q2=quantize(w2)
    path.parent.mkdir(parents=True,exist_ok=True)
    with path.open("wb") as out:
        out.write(struct.pack("<4sfff",b"KWS1",threshold,s1,s2))
        out.write(np.r_[b1,b2].astype("<f4").tobytes())
        out.write(q1.tobytes())
        out.write(q2.tobytes())

def stream_vectors(audio, with_bounds=False):
    frames=features(np.pad(audio,(3200,3200)))
    prefix=np.vstack([np.zeros(BANDS,dtype="float32"),np.cumsum(frames,axis=0)])
    choices=[]
    ranges=[]
    for width in WINDOWS:
        ends=np.arange(width+(min(WINDOWS)-width)%2,len(frames)+1,2)
        positions=np.linspace(0,width,BUCKETS+1,dtype=int)[None,:]+ends[:,None]-width
        parts=(prefix[positions[:,1:]]-prefix[positions[:,:-1]])/np.diff(positions,axis=1)[:,:,None]
        variable=np.ptp(parts,axis=1).mean(axis=1)>.11
        choices.append(parts[variable].reshape(-1,BANDS*BUCKETS))
        if with_bounds:
            ranges.append(np.column_stack((ends[variable]-width,ends[variable]))*.02-.20)
    vectors=np.concatenate(choices).astype("float32")
    return (vectors,np.concatenate(ranges)) if with_bounds else vectors

def scores(choices,params):
    w1,b1,w2,b2=params
    return np.maximum(choices@w1.T+b1,0)@w2+b2

def stream_score(audio,params):
    return float(scores(stream_vectors(audio),params).max(initial=-100))

def hard_windows(root,held,params,seed):
    rng=np.random.default_rng(seed)
    samples_out,labels_out=[],[]
    for voice in sorted(root.iterdir()):
        if not voice.is_dir() or voice.name==held:
            continue
        for path in sorted(voice.glob("*.wav")):
            clip=samples(path)
            positive=path.name.startswith(("wake","follow"))
            if path.name.startswith("follow"):
                # Locate the synthesized keyword in the leading portion only.
                base=[len(samples(ref)) for ref in voice.glob("wake-*.wav")]
                clip=clip[:int(np.median(base)*1.10)]
            for take in (clip,augment(clip,rng),augment(clip,rng)):
                options=stream_vectors(take)
                if not len(options):
                    continue
                n=min(8 if positive else 18,len(options))
                high=np.argpartition(scores(options,params),-n)[-n:]
                samples_out.extend(options[high])
                labels_out.extend([float(positive)]*n)
    return np.stack(samples_out), np.asarray(labels_out,dtype="float32")

def main():
    arg=argparse.ArgumentParser()
    arg.add_argument("clips",type=Path)
    arg.add_argument("model",type=Path)
    arg.add_argument("--held-out",default="zh_CN-xiao_ya-medium")
    arg.add_argument("--extra-test",type=Path)
    args=arg.parse_args()
    x,y=training_data(args.clips,args.held_out,410)
    params=fit(x,y,54)
    for round_index in range(4):
        harder,classes=hard_windows(args.clips,args.held_out,params,120+round_index)
        params=fit(np.concatenate([x,harder]),np.concatenate([y,classes]),78+round_index,params,steps=850)
    w1,b1,w2,b2=params
    s1,q1=quantize(w1)
    s2,q2=quantize(w2)
    quantized=(q1.astype("float32")*s1,b1,q2.astype("float32")*s2,b2)
    rng=np.random.default_rng(975)
    scores=[]
    calibration=[]
    for folder in sorted(args.clips.iterdir()):
        if not folder.is_dir():
            continue
        for path in sorted(folder.glob("*.wav")):
            audio=samples(path)
            for variant,clip in enumerate((audio,augment(audio,rng))):
                score=stream_score(clip,quantized)
                positive=path.name.startswith(("wake","follow"))
                row=(path.stem,variant,positive,round(score,3))
                if folder.name==args.held_out:
                    scores.append(row)
                elif not positive:
                    calibration.append(score)
    threshold=max(1.8,float(np.quantile(calibration,.993)))
    stats={}
    for label,rows in (
        ("wake",[r for r in scores if r[0].startswith("wake")]),
        ("same-sentence",[r for r in scores if r[0].startswith("follow")]),
        ("non-wake",[r for r in scores if not r[2]]),
    ):
        matches=sum(r[3]>=threshold for r in rows)
        stats[label]={"triggered":matches,"total":len(rows),
                      "score_range":[min(r[3] for r in rows),max(r[3] for r in rows)]}
    if args.extra_test:
        stats["reference-clips"]={
            p.stem:round(stream_score(samples(p),quantized),3) for p in sorted(args.extra_test.glob("*.wav"))
        }
    write_model(args.model,threshold,w1,b1,w2,b2)
    result={"samples":len(x),"held_out":args.held_out,"threshold":round(threshold,3),"scores":stats}
    args.model.with_suffix(".json").write_text(json.dumps(result,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
    print(json.dumps(result,ensure_ascii=False),flush=True)

if __name__=="__main__":
    main()