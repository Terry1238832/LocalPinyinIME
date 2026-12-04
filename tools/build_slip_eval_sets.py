#!/usr/bin/env python3
"""Keystroke-slip cases for LocalPinyinImeEval: each full-pinyin case typed
with one slip (two keys swapped, a neighbouring key hit, a key missed or
doubled); the expected text is unchanged. Files with more than 1,500 cases are
sampled evenly. Used for the 1.15.0 measurements in docs/CONTEXT_MODEL.md:

  python tools/build_slip_eval_sets.py <output dir> tests/data/colloquial_dev.tsv \
      tests/data/colloquial_test.tsv tests/data/heldout_dialogue_sentences.tsv \
      tests/data/heldout_dialogue_context.tsv tests/data/heldout_context.tsv \
      tests/data/typing_holdout.tsv tests/data/typing_fresh.tsv tests/data/typing_independent.tsv

Writes slips_short.tsv (pinyin of up to 8 letters) and slips_long.tsv.
"""
import random
import sys
from pathlib import Path

ROWS = ["qwertyuiop", "asdfghjkl", "zxcvbnm"]
POSITION = {letter: (row, column) for row, keys in enumerate(ROWS) for column, letter in enumerate(keys)}


def neighbours(letter):
    row, column = POSITION[letter]
    found = []
    for down, right in ((0, -1), (0, 1), (-1, 0), (-1, 1), (1, 0), (1, -1)):
        r, c = row + down, column + right
        if 0 <= r < 3 and 0 <= c < len(ROWS[r]):
            found.append(ROWS[r][c])
    return found


def slip(pinyin, rng):
    kind = rng.choice(["swap", "near", "drop", "double"])
    if len(pinyin) < 3:
        return None
    index = rng.randrange(1, len(pinyin) - 1) if kind == "swap" else rng.randrange(len(pinyin))
    if kind == "swap":
        if pinyin[index] == pinyin[index + 1]:
            return None
        return pinyin[:index] + pinyin[index + 1] + pinyin[index] + pinyin[index + 2:]
    if kind == "near":
        return pinyin[:index] + rng.choice(neighbours(pinyin[index])) + pinyin[index + 1:]
    if kind == "drop":
        return pinyin[:index] + pinyin[index + 1:]
    return pinyin[:index] + pinyin[index] + pinyin[index:]


def main():
    rng = random.Random(20261204)
    out = Path(sys.argv[1])
    out.mkdir(parents=True, exist_ok=True)
    short, long = [], []
    for name in sys.argv[2:]:
        lines = [line for line in Path(name).read_text(encoding="utf-8").splitlines() if line and not line.startswith("#")]
        for line in lines[::max(1, len(lines) // 1500)]:
            parts = line.split("\t")
            pinyin, text = parts[0], parts[1]
            if not pinyin.isalpha() or not pinyin.islower():
                continue
            typed = slip(pinyin, rng)
            if not typed or typed == pinyin:
                continue
            (short if len(pinyin) <= 8 else long).append(f"{typed}\t{text}\tslip:{pinyin}")
    (out / "slips_short.tsv").write_text("".join(row + "\n" for row in short), encoding="utf-8", newline="\n")
    (out / "slips_long.tsv").write_text("".join(row + "\n" for row in long), encoding="utf-8", newline="\n")
    print(len(short), len(long))


if __name__ == "__main__":
    main()
