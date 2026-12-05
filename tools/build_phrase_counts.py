"""Build the chat phrase resources used for short input and for initials.

phrase_zh.lm: how often a two to ten character phrase is a whole clause of real
chat text (LCCC-base, tools/fetch_context_corpus.py) says more about what someone
means by nicai than the lexicon does: 你猜 occurs 9,121 times and 你才 287. Only
hashes and rounded counts are stored. It was not rebuilt from LCCC-large in
1.16.0: that reordered standalone words and half-typed pinyin for no net gain.

Format (little endian): "LPPC", u32 version 1, u32 n, n sorted u32 keys (high
half of FNV-1a over UTF-16 units), n u8 levels (log10(count) * 32).

phrase_initials_zh.tsv (LCCC-large since 1.16.0, LCCC-base before): the most
frequent whole clauses for each string of initials (ndlm: 你到了吗; with a, e or o
for a character without an initial, zmza: 这么早啊, since 1.16.0), which no
decoding can rank as well as simply having seen them; the engine also reads them
as pieces of longer initials. This one holds text: clauses of two to ten
characters seen at least ten times, so everyday expressions rather than anyone's
own words. One line for each key, sorted by UTF-8 bytes: key, a tab, phrases
best first separated by |.

The clauses are counted in shards on disk (one pass writes each clause to a
shard by its hash, then each shard is counted alone), so LCCC-large's 1 GB of
text needs a few hundred MB of memory rather than every distinct clause at once.

Evaluation sentences are not held out here. The counts come from the chat text,
not from the tests, and an input method has to know a sentence as common as 你吃
了吗 (held out, 你吃了么 would win with a fifth of its count). The chat evaluation
sets are held out by dialogue, so they remain the fair measure.

Authoring-time requirement: pypinyin.

Without --output only the initials table is written, with its own metadata:

  python tools/build_phrase_counts.py --input <work>/train/lccc_large.txt
                                      --initials-output resources/dictionary/phrase_initials_zh.tsv
  python tools/build_phrase_counts.py --input <work>/train/lccc.txt --output resources/dictionary/phrase_zh.lm
                                      --initials-output <scratch>/phrase_initials_base.tsv
"""
from __future__ import annotations

import argparse
import array
import hashlib
import json
import math
import sys
import tempfile
import zlib
from collections import Counter, defaultdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from build_context_lm import HAN_RUN  # noqa: E402
from phrase_filters import unwanted  # noqa: E402
from pypinyin import Style, lazy_pinyin  # noqa: E402

COUNT_LENGTHS = 2, 10
COUNT_MINIMUM = 5
INITIALS_LENGTHS = 2, 10
INITIALS_MINIMUM = 10
INITIALS_LONGEST_KEY = 12
PHRASES_PER_KEY = 9
SHARDS = 32
# Letters no syllable begins with; a, e and o begin zero-initial syllables.
NEVER_INITIALS = set("iuv")


def key(text: str) -> int:
    value = 0xCBF29CE484222325
    data = text.encode("utf-16-le")
    for index in range(0, len(data), 2):
        value = ((value ^ (data[index] | data[index + 1] << 8)) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return value >> 32


def initials(text: str) -> str:
    return "".join(syllable[0] for syllable in lazy_pinyin(text, style=Style.NORMAL, errors="ignore"))


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--output", type=Path, help="phrase_zh.lm; omitted, only the initials table is built")
    parser.add_argument("--initials-output", type=Path, required=True)
    parser.add_argument("--initials-minimum", type=int, default=INITIALS_MINIMUM)
    args = parser.parse_args()
    shortest, longest = min(COUNT_LENGTHS[0], INITIALS_LENGTHS[0]), max(COUNT_LENGTHS[1], INITIALS_LENGTHS[1])
    minimum = min(COUNT_MINIMUM, args.initials_minimum)
    wanted: dict[str, int] = {}
    digest = hashlib.sha256()
    with tempfile.TemporaryDirectory(prefix="phrase_shards_") as directory:
        paths = [Path(directory) / f"{index:02d}.txt" for index in range(SHARDS)]
        shards = [shard.open("w", encoding="utf-8", newline="\n", buffering=1 << 20) for shard in paths]
        with args.input.open("rb") as raw:
            for block in iter(lambda: raw.read(1 << 24), b""):
                digest.update(block)
        with args.input.open(encoding="utf-8") as lines:
            for line in lines:
                for clause in HAN_RUN.findall(line):
                    if shortest <= len(clause) <= longest:
                        shards[zlib.crc32(clause.encode("utf-8")) % SHARDS].write(clause + "\n")
        for shard in shards:
            shard.close()
        for shard in paths:
            counts = Counter(shard.read_text(encoding="utf-8").splitlines())
            wanted.update((phrase, count) for phrase, count in counts.items() if count >= minimum and not unwanted(phrase))

    kept: dict[int, int] = {}
    for phrase, count in wanted.items():
        if args.output and COUNT_LENGTHS[0] <= len(phrase) <= COUNT_LENGTHS[1] and count >= COUNT_MINIMUM:
            hashed = key(phrase)
            kept[hashed] = max(kept.get(hashed, 0), min(255, round(math.log10(count) * 32)))
    keys = sorted(kept)
    if args.output:
        with args.output.open("wb") as out:
            out.write(b"LPPC")
            array.array("I", [1, len(keys)]).tofile(out)
            array.array("I", keys).tofile(out)
            out.write(bytes(kept[item] for item in keys))

    by_initials: dict[str, list[tuple[int, str]]] = defaultdict(list)
    for phrase, count in wanted.items():
        if not INITIALS_LENGTHS[0] <= len(phrase) <= INITIALS_LENGTHS[1] or count < args.initials_minimum:
            continue
        typed = initials(phrase)
        if len(typed) == len(phrase) and len(typed) <= INITIALS_LONGEST_KEY and typed.isascii() and typed.isalpha() and not set(typed) & NEVER_INITIALS:
            by_initials[typed].append((-count, phrase))
    with args.initials_output.open("wb") as out:
        for typed in sorted(by_initials, key=lambda item: item.encode("utf-8")):
            phrases = [phrase for _, phrase in sorted(by_initials[typed])[:PHRASES_PER_KEY]]
            out.write((typed + "\t" + "|".join(phrases) + "\n").encode("utf-8"))

    metadata = {"format": "LPPC", "format_version": 1, "phrases": len(keys), "minimum_count": COUNT_MINIMUM, "lengths": list(COUNT_LENGTHS)} if args.output else {}
    metadata.update({"initials_keys": len(by_initials), "initials_minimum_count": args.initials_minimum, "initials_lengths": list(INITIALS_LENGTHS),
                     "phrases_per_key": PHRASES_PER_KEY, "input": args.input.name, "input_sha256": digest.hexdigest()})
    Path(str(args.output or args.initials_output) + ".metadata.json").write_text(json.dumps(metadata, ensure_ascii=False, indent=2) + "\n", encoding="utf-8", newline="\n")
    print(json.dumps(metadata))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
