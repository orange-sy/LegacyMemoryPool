"""Fine-tune KWS1 on full-word confusions and microphone-level non-speech."""

import argparse
import json
import struct
from pathlib import Path

import numpy as np

from adapt_wake import top, vary
from fit_matched_wake import collect_neural, load_human, profile, segment
from train_wake import fit, load_model, read_pcm, scores, stream_vectors, training_data, write_model


def partial_words(group):
    for info, audio in group:
        for begin, end in info["wake"]:
            word = segment(audio, begin, end)
            yield word[len(word) * 47 // 100:]  # Keep the ending while removing the first syllable.


def windows(clips, rng, alternate=False, background=0):
    for clip in clips:
        yield stream_vectors(clip)
        if alternate:
            varied = vary(clip, rng, mild=True)
            mixed = varied + rng.normal(0, background, len(varied))
            yield stream_vectors(mixed)


def cached_windows(clips, rng, alternate=False, background=0):
    return [options for options in windows(clips, rng, alternate, background) if len(options)]


def hard_examples(groups, params):
    return np.asarray([row for group in groups for row in top(group, scores(group, params), 18)],
                      dtype="float32")


def outcomes(groups, model):
    threshold, params = model
    return {name: {"matched": sum(int(scores(rows, params).max(initial=-100) >= threshold) for rows in clips),
                   "clips": len(clips)} for name, clips in groups.items()}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("annotations", "neural", "suffix", "near", "noise", "legacy", "baseline", "output"):
        parser.add_argument(arg, type=Path)
    parser.add_argument("--calibrated-round", type=int, choices=(1, 2, 3))
    parser.add_argument("--calibrated-cutoff", type=float)
    args = parser.parse_args()
    if (args.calibrated_round is None) != (args.calibrated_cutoff is None):
        parser.error("Provide both calibrated round and cutoff")
    if args.calibrated_cutoff is not None and not 0 <= args.calibrated_cutoff < 64:
        parser.error("The KWS1 cutoff must be in [0, 64)")
    if args.baseline.resolve() == args.output.resolve():
        parser.error("Choose a separate candidate file")
    rng = np.random.default_rng(12059)
    baseline = load_model(args.baseline)
    metadata = json.loads((args.neural / "level-report.json").read_text(encoding="utf-8"))
    unknown_voice = "kokoro-" + metadata["held_voice"]
    floor = 10 ** (metadata["reference_background_dbfs"] / 20)
    human = load_human(args.annotations)
    human_positive, human_negative = profile(human, rng)
    neural_positive, neural_negative, neural_holdout = collect_neural(args.neural, unknown_voice, rng)
    legacy_x, legacy_y = training_data(args.legacy, "zh_CN-xiao_ya-medium", 410)

    phrases = sorted(args.suffix.glob("*/*.wav"))
    prefix_train = [read_pcm(file) for file in phrases
                    if file.parent.name != unknown_voice and file.name.startswith("train-")]
    prefix_valid = [read_pcm(file) for file in phrases
                    if file.parent.name == unknown_voice and file.name.startswith("train-")]
    prefix_test = [read_pcm(file) for file in phrases if file.name.startswith("blind-")]
    near_train = [read_pcm(file) for file in sorted(args.near.glob("*/train-*.wav"))
                  if file.parent.name != unknown_voice]
    near_test = [read_pcm(file) for file in sorted(args.near.glob("*/*.wav"))
                 if file.name.startswith("blind-")]
    if not prefix_train or not prefix_valid or not prefix_test:
        raise ValueError("Missing disjoint suffix phrases or held-out voice")
    noise_files = sorted(args.noise.glob("*/*.wav"))
    noise_train = [read_pcm(file) for file in noise_files if file.name.startswith(("1-", "2-", "3-"))]
    cough_valid = [read_pcm(file) for file in noise_files
                   if file.name.startswith("4-") and file.parent.name == "coughing"]
    if not noise_train or not cough_valid:
        raise ValueError("Missing source-disjoint non-speech folds")
    train_speech = cached_windows([*human_negative, *partial_words(human["train"]), *neural_negative,
                                   *near_train, *prefix_train], rng, alternate=True, background=floor)
    train_noise = cached_windows(noise_train, rng, alternate=True, background=floor)
    near_valid = [read_pcm(file) for file in sorted((args.near / unknown_voice).glob("train-*.wav"))]
    validation = {
        "prefix": list(windows(prefix_valid, rng)),
        "near": list(windows(near_valid, rng)),
        "cough": list(windows(cough_valid, rng)),
    }
    validation_wake = list(windows([audio for label, audio in neural_holdout
                                    if label in ("wake", "follow")], rng))
    validation_ending = list(windows(list(partial_words(human["train"])), rng))
    baseline_recall = outcomes({"wake": validation_wake}, baseline)["wake"]["matched"]

    params = tuple(np.atleast_1d(part).copy() for part in baseline[1])
    positives = np.concatenate((np.tile(human_positive, (5, 1)), neural_positive))
    candidates = []
    calibrated = None
    for iteration in range(3):
        hard_speech = hard_examples(train_speech, params)
        hard_noise = hard_examples(train_noise, params)
        inputs = np.concatenate((legacy_x, positives, hard_speech, hard_noise))
        labels = np.concatenate((legacy_y, np.ones(len(positives)),
                                 np.zeros(len(hard_speech) + len(hard_noise)))).astype("float32")
        params = fit(inputs, labels, 819 + iteration, params, steps=540)
        for weight in (.2, .4, .6, .8, 1.0):
            blended = tuple(old * (1 - weight) + new * weight
                            for old, new in zip(baseline[1], params))
            write_model(args.output, baseline[0], *blended)
            _, quantized = load_model(args.output)
            blob = args.output.read_bytes()
            if args.calibrated_round == iteration + 1 and weight == 1.0:
                calibrated = blob[:4] + struct.pack("<f", args.calibrated_cutoff) + blob[8:]
            negative_scores = [scores(rows, quantized).max(initial=-100)
                               for group in (*validation.values(), validation_ending) for rows in group]
            wake_scores = [scores(rows, quantized).max(initial=-100) for rows in validation_wake]
            positive_scores = scores(positives, quantized)
            for cutoff in (baseline[0], 2.5, 3, 3.4, 3.8, 4.2, 4.5, 4.8):
                recall = sum(s >= cutoff for s in wake_scores)
                if recall < baseline_recall:
                    continue
                key = (sum(s >= cutoff for s in negative_scores),
                       max(0, float(max(negative_scores)) - cutoff),
                       -recall, -np.mean(positive_scores >= cutoff))
                model = blob[:4] + struct.pack("<f", cutoff) + blob[8:]
                candidates.append((key, iteration, weight, model))
    if calibrated is not None:
        iteration, weight, chosen = args.calibrated_round - 1, 1.0, calibrated
    else:
        if not candidates:
            raise ValueError("No candidate retained the previous validation recall")
        _, iteration, weight, chosen = min(candidates, key=lambda row: row[0])
    args.output.write_bytes(chosen)
    model = load_model(args.output)
    ratings = {
        "human_wake": list(windows([segment(audio, *bounds) for info, audio in human["test"]
                                    for bounds in info["wake"]], rng)),
        "human_ending_only": list(windows(list(partial_words(human["test"])), rng)),
        "synthetic_wake": list(windows([audio for label, audio in neural_holdout
                                        if label in ("wake", "follow")], rng)),
        "held_suffix_phrases": list(windows(prefix_test, rng)),
        "held_near_matches": list(windows(near_test, rng)),
    }
    for category in sorted({file.parent.name for file in noise_files}):
        ratings["held_" + category] = list(windows([read_pcm(file) for file in noise_files
                                                     if file.name.startswith("5-")
                                                     and file.parent.name == category], rng))
    report = {"round": iteration + 1, "blend": weight, "threshold": model[0],
              "before": outcomes(ratings, baseline), "after": outcomes(ratings, model)}
    args.output.with_suffix(".json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report, indent=2), flush=True)


if __name__ == "__main__":
    main()
