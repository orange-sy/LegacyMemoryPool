"""Train from annotated HoloCubic speech and level-matched neural TTS."""
import argparse
import hashlib
import json
from pathlib import Path

import numpy as np

from adapt_wake import speech_region, top, vary
from train_wake import fit, load_model, read_pcm, scores, stream_score, stream_vectors, training_data, write_model

RATE=16000


def segment(audio,start,end):
    if not 0 <= start < end <= len(audio)/RATE:
        raise ValueError(f"Invalid interval: {start}–{end}")
    return audio[round(start*RATE):round(end*RATE)]


def load_human(path):
    groups={"train":[],"test":[]}
    fingerprints=set()
    for entry in json.loads(path.read_text(encoding="utf-8")):
        audio=read_pcm(Path(entry["path"]))
        fingerprint=hashlib.sha256(audio.tobytes()).digest()
        if fingerprint in fingerprints:
            raise ValueError("Duplicate recording in enrollment manifest")
        fingerprints.add(fingerprint)
        groups[entry["split"]].append((entry,audio))
    if not groups["train"] or not groups["test"]:
        raise ValueError("Use separate training and independent test recordings")
    return groups


def positive_windows(clip,rng,count,limit):
    output=[]
    for variant in (clip,*(vary(clip,rng,mild=True) for _ in range(count))):
        vectors,bounds=stream_vectors(variant,with_bounds=True)
        duration=len(variant)/RATE
        overlap=np.minimum(bounds[:,1],duration)-np.maximum(bounds[:,0],0)
        union=np.maximum(bounds[:,1],duration)-np.minimum(bounds[:,0],0)
        accepted=(overlap/duration>=.71)&(overlap/(bounds[:,1]-bounds[:,0])>=.62)
        output.extend(top(vectors[accepted],(overlap/union)[accepted],limit))
    return output


def negative_windows(clips,params,rng,count):
    output=[]
    for clip in clips:
        for variant in (clip,*(vary(clip,rng,mild=True) for _ in range(count))):
            vectors=stream_vectors(variant)
            output.extend(top(vectors,scores(vectors,params),16))
    return np.asarray(output,dtype="float32")


def collect_neural(root,holdout,rng):
    positive,negative,held=[],[],[]
    for folder in sorted(p for p in root.iterdir() if p.is_dir()):
        examples=[(p.stem.split("-")[0],read_pcm(p)) for p in sorted(folder.glob("*.wav"))]
        starts=[speech_region(pcm) for label,pcm in examples if label=="wake"]
        typical=int(np.median([hi-lo for lo,hi in starts]))
        if folder.name==holdout:
            held=examples
            continue
        for label,pcm in examples:
            if label=="wake":
                lo,hi=speech_region(pcm)
                positive.extend(positive_windows(pcm[lo:hi],rng,7,9))
            elif label=="follow":
                lo,_=speech_region(pcm)
                positive.extend(positive_windows(pcm[lo:lo+typical],rng,3,6))
            else:
                negative.append(pcm)
    return np.asarray(positive,dtype="float32"),negative,held


def profile(groups,rng):
    positive,negative=[],[]
    for info,audio in groups["train"]:
        for begin,end in info["wake"]:
            positive.extend(positive_windows(segment(audio,begin,end),rng,23,11))
        negative.append(segment(audio,0,.235))
        negative.extend(segment(audio,*interval) for name in ("quiet","normal") for interval in info[name])
    return np.asarray(positive,dtype="float32"),negative


def entry(clip,old,new):
    before=stream_score(clip,old[1])
    after=stream_score(clip,new[1])
    return {"before":before>=old[0],"after":after>=new[0],
            "old":round(before,3),"new":round(after,3)}


def measure(human,held,old,new):
    report={"wake":[],"follow":[],"real_nonwake":[],"real_recordings":[],"synthetic_holdout":{}}
    for info,audio in human:
        report["real_recordings"].append(entry(audio,old,new))
        for start,end in info["wake"]:
            report[info["group"]].append(entry(segment(audio,start,end),old,new))
        for key in ("normal","quiet"):
            for interval in info[key]:
                report["real_nonwake"].append(entry(segment(audio,*interval),old,new))
    for label in ("wake","follow","close","other"):
        examples=[entry(audio,old,new) for key,audio in held if key==label]
        report["synthetic_holdout"][label]={"total":len(examples),
            "before":sum(r["before"] for r in examples),"after":sum(r["after"] for r in examples)}
    return report


def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("annotations",type=Path)
    cli.add_argument("neural",type=Path)
    cli.add_argument("legacy",type=Path)
    cli.add_argument("baseline",type=Path)
    cli.add_argument("candidate",type=Path)
    cli.add_argument("--near-misses",type=Path,help="Level-matched WAVs from the near-miss corpus")
    args=cli.parse_args()
    if args.candidate.resolve()==args.baseline.resolve():
        cli.error("Candidate path must be different from the baseline")
    old=load_model(args.baseline)
    groups=load_human(args.annotations)
    stats=json.loads((args.neural/"level-report.json").read_text(encoding="utf-8"))
    rng=np.random.default_rng(837)
    human_pos,human_neg=profile(groups,rng)
    neural_pos,neural_neg,neural_held=collect_neural(args.neural,"kokoro-"+stats["held_voice"],rng)
    close_held=[]
    if args.near_misses:
        held_voice="kokoro-"+stats["held_voice"]
        for folder in sorted(p for p in args.near_misses.iterdir() if p.is_dir()):
            for path in sorted(folder.glob("*.wav")):
                clip=read_pcm(path)
                if folder.name==held_voice or path.name.startswith("blind-"):
                    close_held.append(clip)
                else:
                    neural_neg.append(clip)
    if not len(human_pos) or not len(neural_pos) or not neural_neg or not neural_held:
        raise ValueError("Missing positive training or independent synthetic material")
    speech_rms=10**(stats["reference_speech_dbfs"]/20)
    background_rms=10**(stats["reference_background_dbfs"]/20)
    def rehearsal_room(clip,generator):
        level=clip*speech_rms/max(float(np.std(clip)),1e-7)
        varied=vary(level,generator,mild=True)
        return varied+generator.normal(0,background_rms,len(varied))
    x,y=training_data(args.legacy,"zh_CN-xiao_ya-medium",410,rehearsal_room)
    params=tuple(np.atleast_1d(p).copy() for p in old[1])
    positives=np.concatenate((np.tile(human_pos,(5,1)),neural_pos))
    previous_negatives=None
    for iteration in range(4):
        real_neg=negative_windows(human_neg,params,rng,5)
        synth_neg=negative_windows(neural_neg,params,rng,2)
        negatives=np.concatenate((np.tile(real_neg,(6,1)),synth_neg))
        rehearsal=negatives if previous_negatives is None else np.concatenate((negatives,previous_negatives))
        features=np.concatenate((x,positives,rehearsal))
        targets=np.r_[y,np.ones(len(positives)),np.zeros(len(rehearsal))].astype("float32")
        params=fit(features,targets,330+iteration,params,steps=790)
        previous_negatives=negatives
    write_model(args.candidate,old[0],*params)
    _,quantized=load_model(args.candidate)
    train_neg=np.asarray([stream_score(clip,quantized) for clip in neural_neg])
    user_threshold=max(stream_score(clip,quantized) for clip in human_neg)+.40
    threshold=max(1.8,float(np.quantile(train_neg,.993))+.20,user_threshold)
    if threshold>=64:
        raise ValueError("Threshold is outside the HoloCubic model format")
    write_model(args.candidate,threshold,*params)
    new=load_model(args.candidate)
    report={"frames_from_human":len(human_pos),"threshold":round(threshold,3),
            "human_recordings":{"train":len(groups["train"]),"test":len(groups["test"])},
            "measured_levels":stats,**measure(groups["test"],neural_held,old,new)}
    if close_held:
        results=[entry(clip,old,new) for clip in close_held]
        report["near_misses"]={"total":len(results),"before":sum(row["before"] for row in results),
                               "after":sum(row["after"] for row in results)}
    args.candidate.with_suffix(".json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    print(json.dumps(report,indent=2),flush=True)


if __name__=="__main__":
    main()
