"""Adapt the HoloCubic wake word to separately labeled device recordings."""
import argparse
import hashlib
import json
from pathlib import Path

import numpy as np

from train_wake import (
    fit, load_model, read_pcm, samples, scores, stream_score, stream_vectors,
    training_data, write_model,
)

LABELS = ("wake", "follow", "negative")
SAMPLE_RATE = 16000


def split_recordings(root):
    """Hold out whole recordings before extracting features or augmenting."""
    taken = set()
    train, test = {}, {}
    for label in LABELS:
        paths = sorted((root / label).glob("*.wav"))
        if len(paths) < 3:
            raise ValueError(f"{label}: need at least 3 recordings to train and hold one out")
        clips = []
        for path in paths:
            pcm = read_pcm(path)
            if len(pcm) < SAMPLE_RATE//2 or np.ptp(pcm) < .0003:
                raise ValueError(f"No usable audio: {path.name}")
            digest = hashlib.sha256(pcm.tobytes()).digest()
            if digest in taken:
                raise ValueError(f"Repeated recording: {path.name}")
            taken.add(digest)
            clips.append(pcm)
        train[label], test[label] = clips[:-1], clips[-1:]
    return train, test


def speech_region(audio):
    frame = SAMPLE_RATE // 100
    length = len(audio) // frame
    rms = np.std(audio[:length*frame].reshape(length, frame), axis=1)
    threshold = max(float(np.quantile(rms, .2))*2, float(np.quantile(rms, .94))*.14, .00024)
    above = rms > threshold
    activity = np.flatnonzero(above[:-2] & above[1:-1] & above[2:])
    if not len(activity):
        raise ValueError("A wake recording has no sustained speech")
    first = max(0, (int(activity[0])-5)*frame)
    end = min(len(audio), (int(activity[-1])+9)*frame)
    return first,end


def vary(audio, rng, mild=False):
    """Preserve the microphone's room noise and vary gain, speed and SNR."""
    drift = .06 if mild else .12
    speed = rng.uniform(1-drift, 1+drift)
    time = np.arange(0, len(audio), speed)
    new = np.interp(time, np.arange(len(audio)), audio)
    new *= rng.uniform(.70, 1.28)
    noise = max(float(np.std(new)), .0003) * rng.uniform(.015, .09)
    new += rng.normal(0, noise, len(new))
    pre, post = rng.integers(0, 1400, 2)
    return np.clip(np.pad(new, (int(pre),int(post))), -1.,1.).astype("float32")


def top(options, ranking, limit):
    n = min(len(options), limit)
    if not n:
        return options
    return options[np.argpartition(ranking,-n)[-n:]]


def user_windows(recordings, params, seed):
    rng = np.random.default_rng(seed)
    anchors = []
    wake_clips = []
    for audio in recordings["wake"]:
        lo, hi = speech_region(audio)
        fragment = audio[lo:hi]
        options = stream_vectors(fragment)
        if not len(options):
            raise ValueError("A wake recording did not produce any candidate windows")
        anchors.extend(top(options, scores(options, params), 5))
        wake_clips.append(fragment)
    anchors = np.asarray(anchors)
    expected = int(np.median([len(clip) for clip in wake_clips]))
    positive, negative = [], []
    for label in LABELS:
        for index,audio in enumerate(recordings[label]):
            if label == "wake":
                clip = wake_clips[index]
            elif label == "follow":
                lo,_ = speech_region(audio)
                # Compare the beginning with standalone recordings of the keyword.
                clip = audio[lo:lo+min(26880, int(expected*1.25))]
            else:
                clip = audio
            for sample in (clip, *(vary(clip,rng) for _ in range(14))):
                options = stream_vectors(sample)
                if not len(options):
                    continue
                model_score = scores(options,params)
                if label == "negative":
                    negative.extend(top(options,model_score,22))
                    continue
                dist = np.mean((options[:,None,:]-anchors[None,:,:])**2,axis=2).min(axis=1)
                rank = -dist + .0015*model_score
                positive.extend(top(options,rank,8))
    if not positive or not negative:
        raise ValueError("No usable windows from the enrollment clips")
    values = np.asarray(positive+negative,dtype="float32")
    labels = np.r_[np.ones(len(positive)),np.zeros(len(negative))].astype("float32")
    return values,labels


def compare(test, old, new):
    output = {}
    for label in LABELS:
        rows = []
        for audio in test[label]:
            before = stream_score(audio,old[1])
            after = stream_score(audio,new[1])
            rows.append({
                "before": before >= old[0], "after": after >= new[0],
                "old_score": round(before,3), "new_score": round(after,3),
            })
        output[label] = rows
    return output


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("recordings",type=Path,help="WAV folders wake, follow and negative")
    cli.add_argument("synthetic",type=Path,help="Existing synthetic training corpus")
    cli.add_argument("baseline",type=Path,help="KWS1 model currently on the board")
    cli.add_argument("candidate",type=Path,help="Candidate model, kept separate from the baseline")
    cli.add_argument("--synthetic-holdout",default="zh_CN-xiao_ya-medium")
    args = cli.parse_args()
    if args.baseline.resolve() == args.candidate.resolve():
        cli.error("Candidate must use a different path from the installed model")
    train, test = split_recordings(args.recordings)
    baseline = load_model(args.baseline)
    x,y = training_data(args.synthetic,args.synthetic_holdout,410)
    params = tuple(np.atleast_1d(value).copy() for value in baseline[1])
    for iteration in range(2):
        personal, tags = user_windows(train,params,190+iteration)
        params = fit(np.concatenate((x,np.tile(personal,(4,1)))),
                     np.concatenate((y,np.tile(tags,4))),38+iteration,params,steps=560)
    # Re-read the quantized weights so calibration and evaluation match the board.
    write_model(args.candidate,baseline[0],*params)
    _, quantized = load_model(args.candidate)
    rng = np.random.default_rng(711)
    negative = [stream_score(audio,quantized) for clip in train["negative"]
                for audio in (clip, *(vary(clip,rng,mild=True) for _ in range(4)))]
    synthetic_negative = [
        stream_score(samples(path),quantized)
        for voice in args.synthetic.iterdir() if voice.is_dir() and voice.name!=args.synthetic_holdout
        for path in voice.glob("*.wav") if not path.name.startswith(("wake","follow"))
    ]
    cutoff = max(1.8,float(np.quantile(synthetic_negative,.993)),max(negative)+.25)
    write_model(args.candidate,cutoff,*params)
    candidate = load_model(args.candidate)
    report = {
        "training_recordings": {label:len(clip) for label,clip in train.items()},
        "thresholds": {"before":round(baseline[0],3),"after":round(candidate[0],3)},
        "recording_holdout":compare(test,baseline,candidate),
    }
    synthetic_test = {label:[] for label in LABELS}
    for path in sorted((args.synthetic / args.synthetic_holdout).glob("*.wav")):
        label = path.stem.split("-",1)[0]
        synthetic_test[label if label in LABELS else "negative"].append(read_pcm(path))
    if any(synthetic_test.values()):
        synthetic_results = compare(synthetic_test,baseline,candidate)
        report["synthetic_holdout"] = {
            label:{"total":len(rows),
                   "before":sum(row["before"] for row in rows),
                   "after":sum(row["after"] for row in rows)}
            for label,rows in synthetic_results.items()
        }
    args.candidate.with_suffix(".json").write_text(json.dumps(report,indent=2)+"\n",encoding="utf-8")
    print(json.dumps(report,indent=2))


if __name__ == "__main__":
    main()