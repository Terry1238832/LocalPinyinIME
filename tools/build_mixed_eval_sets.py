#!/usr/bin/env python3
"""Derive initials-only and mixed (full pinyin + last initial) cases from the
repository's sentence sets, for LocalPinyinImeEval.

  init_*:   every character typed as its initial (wzdl, 我知道了);
  mixed_*:  every character spelled but the last, typed as its initial
            (nihaom, 你好吗);
  mixed2_*: every character spelled but the last two, typed as initials
            (chifanlm, 吃饭了吗);
  initv_*:  initials that include a vowel-initial character (zmza, 这么早啊).

Readings come from the lexicons' single characters. Used for the 1.14.0
measurements in docs/CONTEXT_MODEL.md. Usage:
  python tools/build_mixed_eval_sets.py . <output dir>
"""
import sys
from pathlib import Path

root, out = Path(sys.argv[1]), Path(sys.argv[2])
out.mkdir(parents=True, exist_ok=True)
readings: dict[str, set[str]] = {}
for name in ("core_zh_pinyin.tsv", "standard_zh_pinyin.tsv", "local_core_zh_pinyin.tsv"):
    for line in open(root / "resources/dictionary" / name, encoding="utf-8"):
        if line.startswith("#"):
            continue
        parts = line.rstrip("\n").split("\t")
        if len(parts) >= 2 and len(parts[1]) == 1:
            readings.setdefault(parts[1], set()).add(parts[0])
syllables = set().union(*readings.values())


def segment(pinyin: str, text: str):
    n = len(text)
    # memo: (pos, index) -> list of syllables or None
    memo = {}

    def go(pos, index):
        if index == n:
            return [] if pos == len(pinyin) else None
        key = (pos, index)
        if key in memo:
            return memo[key]
        result = None
        char = text[index]
        for end in range(min(len(pinyin), pos + 6), pos, -1):
            piece = pinyin[pos:end]
            if piece in readings.get(char, ()) :
                rest = go(end, index + 1)
                if rest is not None:
                    result = [piece] + rest
                    break
        memo[key] = result
        return result

    return go(0, 0)


def han(text):
    return all(0x3400 <= ord(c) <= 0x9FFF for c in text)


SETS = {
    "colloquial_dev": "colloquial_dev.tsv",
    "colloquial_test": "colloquial_test.tsv",
    "dialogue": "heldout_dialogue_sentences.tsv",
    "typing": ["typing_holdout.tsv", "typing_fresh.tsv", "typing_independent.tsv"],
}
for label, files in SETS.items():
    files = files if isinstance(files, list) else [files]
    init_rows, mixed_rows, mixed2_rows, vowel_rows = [], [], [], []
    for file in files:
        for line in open(root / "tests/data" / file, encoding="utf-8"):
            if line.startswith("#") or not line.strip():
                continue
            parts = line.rstrip("\n").split("\t")
            pinyin, text, source = parts[0], parts[1], parts[2] if len(parts) > 2 else file
            if not han(text):
                continue
            pieces = segment(pinyin, text)
            if not pieces:
                continue
            initials = "".join(p[0] for p in pieces)
            if 2 <= len(initials) <= 12:
                if not set(initials) & set("aeiouv"):
                    init_rows.append(f"{initials}\t{text}\t{source}")
                else:
                    vowel_rows.append(f"{initials}\t{text}\t{source}")
            # Mixed: everything spelled out but the last character's initial.
            if len(pieces) >= 2 and pieces[-1][0] not in "aeiouv" and len(text) <= 12:
                mixed_rows.append(f"{''.join(pieces[:-1])}{pieces[-1][0]}\t{text}\t{source}")
            # Mixed2: the last two characters typed as initials.
            if len(pieces) >= 3 and all(p[0] not in "aeiouv" for p in pieces[-2:]) and len(text) <= 12:
                mixed2_rows.append(f"{''.join(pieces[:-2])}{pieces[-2][0]}{pieces[-1][0]}\t{text}\t{source}")
    for kind, rows in (("init", init_rows), ("mixed", mixed_rows), ("mixed2", mixed2_rows), ("initv", vowel_rows)):
        (out / f"{kind}_{label}.tsv").write_text("".join(r + "\n" for r in rows), encoding="utf-8")
        print(kind, label, len(rows))
