#!/usr/bin/env python3
"""Drop unwanted phrases (tools/phrase_filters.py) from phrase_initials_zh.tsv.

The table is built from chat text by tools/build_phrase_counts.py, which
applies the same list. This applies a list extended later to the shipped table
without rebuilding it: each key keeps its other phrases in order, and a key
left without any is removed.

  python tools/filter_phrase_initials.py resources/dictionary/phrase_initials_zh.tsv
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from phrase_filters import unwanted  # noqa: E402


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("table", type=Path)
    args = parser.parse_args()
    kept_lines: list[bytes] = []
    dropped = removed_keys = 0
    for raw in args.table.read_bytes().splitlines():
        line = raw.decode("utf-8")
        key, phrases = line.split("\t", 1)
        kept = [phrase for phrase in phrases.split("|") if not unwanted(phrase)]
        dropped += phrases.count("|") + 1 - len(kept)
        if not kept:
            removed_keys += 1
            continue
        kept_lines.append((key + "\t" + "|".join(kept)).encode("utf-8"))
    args.table.write_bytes(b"".join(line + b"\n" for line in kept_lines))
    print(f"dropped {dropped} phrases, removed {removed_keys} keys, {len(kept_lines)} keys left")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
