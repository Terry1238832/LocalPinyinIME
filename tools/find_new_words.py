"""Find words that came into use from 2020 on, for review before they join the lexicon.

Reads the Chinese pages tools/fetch_commoncrawl_zh.py keeps (<work>/cc_zh) and,
as the measure of what is not new, older text such as LCCC-large
(<work>/train/lccc_large.txt, 2010s chat).

  python tools/find_new_words.py clean --work <dir>
  python tools/find_new_words.py count --work <dir> --old <dir>/train/lccc_large.txt
  python tools/find_new_words.py check --work <dir> --engine <dir with LocalPinyinImeEval.exe>

clean: prose lines of Chinese pages (no generated spam hosts, gambling or porn
pages, no Traditional-script pages), converted to simplified, each line once:
<work>/cc_clean/<year>.txt, with the site of each line in <year>.hosts.

count: counts every string of 2 to 8 Han characters (64-bit hashes counted with
numpy in hash partitions; about 7 GB of memory and two hours for 230 million
characters) and, for each seen at least
--minimum-total times that no lexicon holds and that does not begin or end with
a grammatical particle: how many sites use it, its count per year, its count in the old text, how freely it
combines with the characters around it (entropy of its left and right
neighbours, a clause edge counting as a new neighbour each time) and how much
more often its parts occur together than apart (the lowest pointwise mutual
information over its split points): <work>/new_words.tsv.

check: drops strings used by fewer than --minimum-sites sites, that combine with too few neighbours or whose parts are
as common apart as together, and pieces of a longer string seen nearly as
often, labels the rest with pinyin (pypinyin), asks the engine
for the full pinyin of each and keeps those it does not put first:
<work>/new_words_review.tsv, those used by the most sites first. Every entry is then reviewed
by hand before it becomes a lexicon batch; nothing here edits the lexicon.

Authoring-time requirements: numpy, opencc (clean) and pypinyin (check).
"""
from __future__ import annotations

import argparse
import contextlib
import gzip
import hashlib
import json
import math
import re
import subprocess
import sys
from collections import defaultdict
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).parent))

FIRST_YEAR = 2020
HAN = re.compile(r"[㐀-鿿]+")
OFFSET = 0x3300  # Han code points 0x3400-0x9FFF become 0x100-0x6CFF; 0 marks anything else
PARTS = 8
CHUNK = 1 << 25
BASE = np.uint64(65599)
LONGEST = 8
# Gambling and porn pages fill much of the Chinese part of Common Crawl.
GAMBLING = re.compile(r"[一二三四五六]肖|特码|平特|开奖|彩金|网投|菠菜|下注|投注|买球|电子游艺|捕鱼|棋牌|老虎机|百家乐|娱乐城|博彩|赌")
PORN = re.compile(r"无码|有码|人妻|巨乳|三级片|伦理片|国产精品|精品视频|偷拍|福利视频|成人视频|成人动漫|裸聊|约炮|一夜情|乱伦|熟女|"
                  r"少妇|萝莉|美臀|情色|色情|淫|骚|屄|操逼|鸡巴|做爱|性爱|性交|口交|av|AV")
# Particles that begin or end a phrase rather than a word.
NOT_FIRST = set("的了着过得地和与及也都就还又被把在是而或并且之其")
NOT_LAST = set("的了着过得地和与及也都就还又被把在是而或并且之其一")
DICTIONARIES = ("core_zh_pinyin.tsv", "local_core_zh_pinyin.tsv", "standard_zh_pinyin.tsv")


def clean(work: Path) -> None:
    from fetch_context_corpus import TRADITIONAL_ONLY, T2S, WEB_SPAM, generated_host
    source, target = work / "cc_zh", work / "cc_clean"
    target.mkdir(exist_ok=True)
    seen: set[int] = set()
    by_year: dict[str, list[Path]] = defaultdict(list)
    for crawl in sorted(path for path in source.iterdir() if path.is_dir()):
        by_year[crawl.name[8:12]].extend(sorted(crawl.glob("*.jsonl.gz")))
    stats = {}
    for year, files in sorted(by_year.items()):
        pages = kept_pages = lines = 0
        with (target / f"{year}.txt").open("w", encoding="utf-8", newline="\n") as out, \
                (target / f"{year}.hosts").open("w", encoding="utf-8", newline="\n") as hosts:
            for path in files:
                for row in gzip.open(path, "rt", encoding="utf-8"):
                    page = json.loads(row)
                    pages += 1
                    text = page["t"]
                    if generated_host(page["u"]) or WEB_SPAM.search(text) or GAMBLING.search(text) or len(PORN.findall(text)) >= 2:
                        continue
                    han = HAN.findall(text)
                    characters = sum(map(len, han))
                    if not characters or sum(ch in TRADITIONAL_ONLY for run in han for ch in run) > 0.01 * characters:
                        continue
                    kept_pages += 1
                    host = re.sub(r"^[a-z]+://", "", page["u"].lower()).split("/", 1)[0].removeprefix("www.")
                    for line in text.splitlines():
                        line = line.strip()
                        count = sum(map(len, HAN.findall(line)))
                        if count < 6 or count < 0.5 * len(line) or PORN.search(line):
                            continue
                        digest = int.from_bytes(hashlib.blake2b(line.encode("utf-8"), digest_size=8).digest(), "little")
                        if digest in seen:
                            continue
                        seen.add(digest)
                        out.write(T2S.convert(line) + "\n")
                        hosts.write(host + "\n")
                        lines += 1
        stats[year] = {"files": len(files), "pages": pages, "kept_pages": kept_pages, "lines": lines}
        print(year, stats[year], flush=True)
    (target / "stats.json").write_text(json.dumps(stats, indent=1) + "\n", encoding="utf-8")


def encode(text_path: Path, codes_path: Path, host_ids: dict[str, int] | None = None) -> tuple[np.memmap, np.memmap | None]:
    """Writes the text as one uint16 per character (0 for anything not Han) and maps it; with
    host_ids, also the id of the site each character comes from (text_path with .hosts)."""
    hosts_path = text_path.with_suffix(".hosts")
    host_codes = codes_path.with_suffix(".host")
    with_hosts = host_ids is not None and hosts_path.exists()
    if (not codes_path.exists() or codes_path.stat().st_mtime < text_path.stat().st_mtime
            or (with_hosts and not host_codes.exists())):
        partial, partial_hosts = codes_path.with_suffix(".part"), host_codes.with_suffix(".hostpart")
        with contextlib.ExitStack() as stack:
            lines = stack.enter_context(text_path.open(encoding="utf-8"))
            out = stack.enter_context(partial.open("wb"))
            if with_hosts:
                sites = stack.enter_context(hosts_path.open(encoding="utf-8"))
                host_out = stack.enter_context(partial_hosts.open("wb"))
            while True:
                block = lines.readlines(1 << 26)
                if not block:
                    break
                points = np.frombuffer("".join(block).encode("utf-32-le"), dtype=np.uint32)
                han = (points >= 0x3400) & (points <= 0x9FFF)
                np.where(han, points - OFFSET, 0).astype(np.uint16).tofile(out)
                np.zeros(1, dtype=np.uint16).tofile(out)
                if with_hosts:
                    ids = [host_ids.setdefault(sites.readline().rstrip("\n"), len(host_ids) + 1) for _ in block]
                    np.repeat(np.array(ids, dtype=np.uint32), [len(line) for line in block]).tofile(host_out)
                    np.zeros(1, dtype=np.uint32).tofile(host_out)
        partial.replace(codes_path)
        if with_hosts:
            partial_hosts.replace(host_codes)
    elif with_hosts:
        for line in hosts_path.open(encoding="utf-8"):
            host_ids.setdefault(line.rstrip("\n"), len(host_ids) + 1)
    codes = np.memmap(codes_path, dtype=np.uint16, mode="r")
    if not with_hosts:
        return codes, None
    sites = np.memmap(host_codes, dtype=np.uint32, mode="r")
    assert len(sites) == len(codes), host_codes
    return codes, sites


def hashes(codes: np.ndarray, start: int, stop: int, n: int) -> tuple[np.ndarray, np.ndarray]:
    """Hashes of the n characters at each position start..stop-1, and which of them are all Han."""
    stop = min(stop, len(codes) - n + 1)
    window = np.asarray(codes[start:stop + n - 1]).astype(np.uint64)
    size = stop - start
    value = np.zeros(size, dtype=np.uint64)
    valid = np.ones(size, dtype=bool)
    for k in range(n):
        part = window[k:k + size]
        valid &= part != 0
        value = value * BASE + part
    value ^= value >> np.uint64(31)
    value *= np.uint64(0xBF58476D1CE4E5B9)
    value ^= value >> np.uint64(29)
    return value, valid


def chunks(codes: np.ndarray, n: int):
    for start in range(0, max(0, len(codes) - n + 1), CHUNK):
        yield start, *hashes(codes, start, start + CHUNK, n)


def frequent(texts: list[np.ndarray], n: int, minimum: int) -> tuple[np.ndarray, np.ndarray]:
    """Sorted hashes of n-grams seen at least minimum times in texts, with their counts."""
    found, counts = [], []
    for part in range(PARTS):
        collected = []
        for codes in texts:
            for _, value, valid in chunks(codes, n):
                value = value[valid]
                collected.append(value[(value >> np.uint64(61)) == np.uint64(part)])
        unique, count = np.unique(np.concatenate(collected), return_counts=True)
        keep = count >= minimum
        found.append(unique[keep])
        counts.append(count[keep])
    order = np.concatenate(found)
    return order, np.concatenate(counts)


def lookup(sorted_hashes: np.ndarray, value: np.ndarray) -> tuple[np.ndarray, np.ndarray]:
    index = np.minimum(np.searchsorted(sorted_hashes, value), len(sorted_hashes) - 1)
    return index, sorted_hashes[index] == value


def text_of(codes: np.ndarray, position: int, n: int) -> str:
    return "".join(chr(int(code) + OFFSET) for code in codes[position:position + n])


def neighbour_entropy(pairs: dict[int, np.ndarray], edges: np.ndarray, totals: np.ndarray) -> np.ndarray:
    """Entropy of each candidate's neighbours; every clause edge counts as a neighbour never seen before."""
    entropy = np.zeros(len(totals))
    for candidate, neighbours in pairs.items():
        total = totals[candidate]
        if total == 0:
            continue
        p = neighbours / total
        entropy[candidate] = float(-(p * np.log(p)).sum()) + edges[candidate] / total * math.log(total)
    return entropy


def count(work: Path, old_paths: list[Path], minimum: int, minimum_total: int, dictionary: Path) -> None:
    known = lexicon_words(dictionary)
    years = sorted(path.stem for path in (work / "cc_clean").glob("*.txt"))
    codes_dir = work / "cc_codes"
    codes_dir.mkdir(exist_ok=True)
    host_ids: dict[str, int] = {}
    encoded = [encode(work / "cc_clean" / f"{year}.txt", codes_dir / f"{year}.u16", host_ids) for year in years]
    texts, sites = [codes for codes, _ in encoded], [hosts for _, hosts in encoded]
    old = [encode(path, codes_dir / f"old_{path.stem}.u16")[0] for path in old_paths]
    characters = sum(int(np.count_nonzero(codes)) for codes in texts)
    old_characters = sum(int(np.count_nonzero(codes)) for codes in old)
    unigram = sum(np.bincount(np.asarray(codes), minlength=1 << 16) for codes in texts)
    print("characters:", characters, "old:", old_characters, flush=True)

    rows: dict[str, dict] = {}
    piece_counts: dict[str, int] = {chr(code + OFFSET): int(unigram[code]) for code in np.nonzero(unigram)[0] if code}
    for n in range(2, LONGEST + 1):
        found, _ = frequent(texts, n, minimum)
        if not len(found):
            break
        found.sort()
        # Each string's count per year and its text, from its first occurrence.
        by_year = np.zeros((len(found), len(years)), dtype=np.int64)
        strings: list[str | None] = [None] * len(found)
        have = np.zeros(len(found), dtype=bool)
        for year, codes in enumerate(texts):
            for start, value, valid in chunks(codes, n):
                index, match = lookup(found, value)
                positions = np.nonzero(match & valid)[0]
                candidates = index[positions]
                by_year[:, year] += np.bincount(candidates, minlength=len(found))
                unique, first = np.unique(candidates, return_index=True)
                new = ~have[unique]
                for candidate, at in zip(unique[new].tolist(), first[new].tolist()):
                    strings[candidate] = text_of(codes, start + int(positions[at]), n)
                have[unique] = True
        totals = by_year.sum(axis=1)
        for candidate, text in enumerate(strings):
            piece_counts[text] = int(totals[candidate])
        wanted = np.array([candidate for candidate, text in enumerate(strings)
                           if totals[candidate] >= minimum_total and text not in known
                           and text[0] not in NOT_FIRST and text[-1] not in NOT_LAST], dtype=np.int64)
        print(f"{n}: {len(found)} strings seen {minimum}+ times, {len(wanted)} to measure", flush=True)
        if not len(wanted):
            continue
        # Their neighbours, and their counts in the old text.
        subset = found[wanted]
        edges = [np.zeros(len(wanted)), np.zeros(len(wanted))]
        pairs: list[list] = [[], []]
        site_pairs = []
        for codes, hosts in zip(texts, sites):
            for start, value, valid in chunks(codes, n):
                index, match = lookup(subset, value)
                positions = np.nonzero(match & valid)[0]
                candidates = index[positions]
                absolute = start + positions
                if hosts is not None:
                    site_pairs.append(np.unique(candidates << 32 | np.asarray(hosts[absolute]).astype(np.int64)))
                left = np.asarray(codes[np.maximum(absolute - 1, 0)]).astype(np.int64)
                left[absolute == 0] = 0
                right = np.asarray(codes[np.minimum(absolute + n, len(codes) - 1)]).astype(np.int64)
                for side, neighbour in enumerate((left, right)):
                    edges[side] += np.bincount(candidates[neighbour == 0], minlength=len(wanted))
                    inner = neighbour != 0
                    pairs[side].append(np.unique(candidates[inner] * 65536 + neighbour[inner], return_counts=True))
        old_counts = np.zeros(len(wanted), dtype=np.int64)
        for codes in old:
            for _, value, valid in chunks(codes, n):
                index, match = lookup(subset, value)
                old_counts += np.bincount(index[match & valid], minlength=len(wanted))
        # How many sites use each: one site can repeat a name thousands of times.
        if site_pairs:
            distinct = np.unique(np.concatenate(site_pairs))
            site_counts = np.bincount(distinct >> 32, minlength=len(wanted))
        else:
            site_counts = np.zeros(len(wanted), dtype=np.int64)
        entropies = []
        for side in range(2):
            keys = np.concatenate([key for key, _ in pairs[side]])
            weights = np.concatenate([weight for _, weight in pairs[side]])
            unique, inverse = np.unique(keys, return_inverse=True)
            merged = np.bincount(inverse, weights=weights)
            bounds = np.searchsorted(unique // 65536, np.arange(len(wanted) + 1))
            grouped = {candidate: merged[bounds[candidate]:bounds[candidate + 1]]
                       for candidate in range(len(wanted)) if bounds[candidate + 1] > bounds[candidate]}
            entropies.append(neighbour_entropy(grouped, edges[side], totals[wanted]))
        for position, candidate in enumerate(wanted.tolist()):
            text, total = strings[candidate], int(totals[candidate])
            cohesion = min(math.log(total * characters / (piece_counts.get(text[:split], total) * piece_counts.get(text[split:], total)))
                           for split in range(1, n))
            rows[text] = {"total": total, "sites": int(site_counts[position]), "years": by_year[candidate].tolist(), "old": int(old_counts[position]),
                          "left": round(float(entropies[0][position]), 3), "right": round(float(entropies[1][position]), 3),
                          "pmi": round(cohesion, 3)}

    with (work / "new_words.tsv").open("w", encoding="utf-8", newline="\n") as out:
        out.write("# text\ttotal\tsites\t" + "\t".join(years) + "\told\tleft\tright\tpmi\n")
        out.write(f"# characters\t{characters}\told\t{old_characters}\n")
        for text, row in sorted(rows.items(), key=lambda item: (-item[1]["sites"], -item[1]["total"])):
            out.write("\t".join([text, str(row["total"]), str(row["sites"]), *map(str, row["years"]), str(row["old"]),
                                 str(row["left"]), str(row["right"]), str(row["pmi"])]) + "\n")


def lexicon_words(dictionary: Path) -> set[str]:
    words = set()
    for path in [dictionary / name for name in DICTIONARIES] + sorted((dictionary / "domains").glob("*.tsv")):
        for line in path.read_text(encoding="utf-8").splitlines():
            fields = line.split("\t")
            if len(fields) >= 2 and not line.startswith("#"):
                words.add(fields[1])
    return words


def check(work: Path, engine: Path, minimum_total: int, minimum_sites: int, minimum_entropy: float, minimum_pmi: float) -> None:
    from pypinyin import Style, lazy_pinyin
    lines = (work / "new_words.tsv").read_text(encoding="utf-8").splitlines()
    header = lines[0].lstrip("# ").split("\t")
    characters, old_characters = int(lines[1].split("\t")[1]), int(lines[1].split("\t")[3])
    years = header[3:header.index("old")]
    rows = []
    for line in lines[2:]:
        fields = line.split("\t")
        text, total, sites = fields[0], int(fields[1]), int(fields[2])
        old, left, right, pmi = int(fields[-4]), float(fields[-3]), float(fields[-2]), float(fields[-1])
        if total < minimum_total or sites < minimum_sites or min(left, right) < minimum_entropy or pmi < minimum_pmi:
            continue
        # How much more often per character than in the old text (1 = no change).
        rise = (total / characters) / ((old + 1) / old_characters)
        rows.append((text, total, sites, fields[3:3 + len(years)], old, left, right, pmi, rise))
    # Strings inside a longer candidate seen nearly as often are pieces of it (唔西迪 of 唔西迪西).
    totals = {row[0]: row[1] for row in rows}
    pieces = set()
    for text, total, *_ in rows:
        for length in range(2, len(text)):
            for start in range(len(text) - length + 1):
                piece = text[start:start + length]
                if piece in totals and totals[piece] < 1.25 * total:
                    pieces.add(piece)
    rows = [row for row in rows if row[0] not in pieces]
    keyed = [(row, "".join(lazy_pinyin(row[0], style=Style.NORMAL))) for row in rows]
    rows = [row for row, key in keyed if key.isascii() and key.isalpha()]
    cases = work / "new_words_cases.tsv"
    with cases.open("w", encoding="utf-8", newline="\n") as out:
        for row, key in keyed:
            if key.isascii() and key.isalpha():
                out.write(key + "\t" + row[0] + "\tnew\n")
    result = subprocess.run([str(engine / "LocalPinyinImeEval.exe"), str(engine), str(cases), "--no-context"],
                            capture_output=True, check=True)
    ranks = [json.loads(line) for line in result.stdout.decode("utf-8").splitlines() if line.startswith("{")]
    assert len(ranks) == len(rows)
    with (work / "new_words_review.tsv").open("w", encoding="utf-8", newline="\n") as out:
        out.write("# text\tpinyin\trank\tfirst\ttotal\tsites\t" + "\t".join(years) + "\told\trise\tleft\tright\tpmi\n")
        for row, rank in sorted(zip(rows, ranks), key=lambda item: (-item[0][2], -item[0][1])):
            if rank["expected_rank"] == 1:
                continue
            text, total, sites, by_year, old, left, right, pmi, rise = row
            out.write("\t".join([text, rank["pinyin"], str(rank["expected_rank"]), rank["candidates"][0] if rank["candidates"] else "",
                                 str(total), str(sites), *by_year, str(old), f"{rise:.1f}", str(left), str(right), str(pmi)]) + "\n")
    print(len(rows), "candidates,", sum(rank["expected_rank"] != 1 for rank in ranks), "not first", flush=True)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("step", choices=("clean", "count", "check"))
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--old", type=Path, nargs="*", default=[])
    parser.add_argument("--minimum", type=int, default=5)
    parser.add_argument("--engine", type=Path)
    parser.add_argument("--dictionary", type=Path, default=Path(__file__).parents[1] / "resources" / "dictionary")
    parser.add_argument("--minimum-total", type=int, default=10)
    parser.add_argument("--minimum-sites", type=int, default=3)
    parser.add_argument("--minimum-entropy", type=float, default=1.0)
    parser.add_argument("--minimum-pmi", type=float, default=1.0)
    args = parser.parse_args()
    if args.step == "clean":
        clean(args.work)
    elif args.step == "count":
        count(args.work, args.old, args.minimum, args.minimum_total, args.dictionary)
    else:
        check(args.work, args.engine, args.minimum_total, args.minimum_sites, args.minimum_entropy, args.minimum_pmi)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
