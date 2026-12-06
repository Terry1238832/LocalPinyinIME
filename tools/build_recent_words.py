"""Write resources/dictionary/recent_words_zh.tsv: lexicon words that came into
use after the text the language models learned from.

The character model (context_zh.lm) and the neural model (neural_zh.lm) were
trained on text written mostly before 2020, so they read a word such as
唔西迪西 or 具身智能 as loose characters, and inside a sentence a common
reading (晚安无锡的戏) wins. For the words in this list the decoder limits
what each character after the first may cost (ScoreWeights::word_floor in
src/engine/pinyin_engine.cpp).

Only words chosen because they are new belong here, not every word the models
have not seen: applied to all of those, the floor lifted rare old words over
common ones and cost five points on held-out sentences. Words a batch gave a
low weight on purpose, so that a common homophone stays first (战疫 after
战役), are left out as well.

usage:
  python tools/build_recent_words.py \
      --batch resources/dictionary/expansion/lexicon_batch_654.tsv \
      --batch resources/dictionary/expansion/lexicon_batch_655.tsv:b655_web_2024_2026,b655_web_2020_2023 \
      --minimum-weight 5500 --output resources/dictionary/recent_words_zh.tsv

A --batch without categories takes every category of that batch.
"""
import argparse
from pathlib import Path

HEADER = [
    "# LocalPinyinIME recent words v1 (tools/build_recent_words.py)",
    "# Lexicon words that came into use after the text the language models learned from;",
    "# inside them the decoder limits what each character costs. word<TAB>batch category",
]


def read_batch(spec: str, minimum_weight: int):
    path, _, wanted = spec.partition(":")
    categories = {name for name in wanted.split(",") if name}
    category = ""
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        if line.startswith("# category:"):
            category = line.split(":", 1)[1].strip()
            continue
        if not line.strip() or line.startswith("#"):
            continue
        fields = line.split("\t")
        if len(fields) < 3:
            raise SystemExit(f"{path}: not key<TAB>word<TAB>weight: {line!r}")
        word, weight = fields[1], int(fields[2])
        if categories and category not in categories:
            continue
        if weight < minimum_weight or len(word) < 2:
            continue
        yield word, category


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--batch", action="append", required=True, help="batch tsv[:category,category...]")
    parser.add_argument("--minimum-weight", type=int, default=5500)
    parser.add_argument("--output", required=True)
    args = parser.parse_args()
    rows, seen = [], set()
    for spec in args.batch:
        for word, category in read_batch(spec, args.minimum_weight):
            if word not in seen:
                seen.add(word)
                rows.append(f"{word}\t{category}")
    Path(args.output).write_text("\n".join(HEADER + rows) + "\n", encoding="utf-8", newline="\n")
    print(f"{len(rows)} words -> {args.output}")


if __name__ == "__main__":
    main()
