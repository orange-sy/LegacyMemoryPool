"""Train an on-device confirmation model on locally recorded non-wake speech."""

import argparse
import json
from pathlib import Path

import numpy as np

from fit_matched_wake import collect_neural, load_human, profile, segment
from refine_wake_rejection import cached_windows, hard_examples, partial_words
from train_wake import fit, load_model, read_pcm, training_data, write_model


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("annotations", "neural", "suffix", "near", "noise", "legacy", "baseline", "output"):
        parser.add_argument(name, type=Path)
    parser.add_argument("non_wake_wav", type=Path, nargs="+",
                        help="Local 16 kHz mono PCM recordings with no full wake phrase")
    parser.add_argument("--confirmation-cutoff", type=float, default=3.25)
    args = parser.parse_args()
    if args.baseline.resolve() == args.output.resolve():
        parser.error("Choose an output path separate from the primary model")
    if not 0 <= args.confirmation_cutoff < 64:
        parser.error("The confirmation cutoff must be in [0, 64)")

    _, primary = load_model(args.baseline)
    rng = np.random.default_rng(512)
    human = load_human(args.annotations)
    # Advance the release seed as in the noisy positive validation run.
    for info, audio in human["test"]:
        for bounds in info["wake"]:
            rng.normal(0, .00048, len(segment(audio, *bounds)) + 1260)
    metadata = json.loads((args.neural / "level-report.json").read_text(encoding="utf-8"))
    held_voice = "kokoro-" + metadata["held_voice"]
    human_positive, human_negative = profile(human, rng)
    neural_positive, neural_negative, _ = collect_neural(args.neural, held_voice, rng)
    positives = np.concatenate((np.tile(human_positive, (5, 1)), neural_positive))

    near_phrases = [read_pcm(path) for folder in (args.suffix, args.near)
                    for path in sorted(folder.glob("*/train-*.wav")) if path.parent.name != held_voice]
    room_noise = [read_pcm(path) for path in sorted(args.noise.glob("*/[123]-*.wav"))]
    speech = cached_windows([*human_negative, *partial_words(human["train"]),
                             *neural_negative, *near_phrases], rng, True, .0006)
    noise = cached_windows(room_noise, rng, True, .0006)
    recordings = [read_pcm(path) for path in args.non_wake_wav]
    local = cached_windows(recordings, rng)
    for _ in range(7):
        local.extend(cached_windows(recordings, rng, True, .00045))
    legacy_x, legacy_y = training_data(args.legacy, "zh_CN-xiao_ya-medium", 410)

    params = tuple(np.atleast_1d(part).copy() for part in primary)
    for step in range(4):
        negatives = np.concatenate((hard_examples(speech, params), hard_examples(noise, params),
                                    np.tile(hard_examples(local, params), (4, 1))))
        inputs = np.concatenate((legacy_x, positives, negatives))
        targets = np.r_[legacy_y, np.ones(len(positives)), np.zeros(len(negatives))].astype("float32")
        params = fit(inputs, targets, 1313 + step, params, steps=420)

    confirmation = tuple(original * .3 + trained * .7 for original, trained in zip(primary, params))
    write_model(args.output, args.confirmation_cutoff, *confirmation)
    args.output.write_bytes(args.baseline.read_bytes() + args.output.read_bytes())


if __name__ == "__main__":
    main()
