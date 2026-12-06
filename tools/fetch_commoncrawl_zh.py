"""Download Chinese web text from Common Crawl's monthly crawls (2020 onwards).

The lexicon and FineWeb-2 (which ends with CC-MAIN-2024-18) know little of the
words that came up after 2020: 唔西迪西, 尊嘟假嘟, 吗喽. Common Crawl publishes
every crawl's plain text as WET files, and each record names the languages
detected in it (WARC-Identified-Content-Language). This reads a few WET files
from every crawl, spread evenly over its file list, and keeps the records whose
main language is Chinese (zho), so that tools can find words by year.

The files are streamed and filtered as they arrive: nothing but the Chinese
records reaches the disk. Each WET file becomes <work>/cc_zh/<crawl>/<index>.jsonl.gz
with one JSON object per page (u: URL, d: crawl date, t: text); a file that is
already there is skipped, so an interrupted run resumes where it stopped. The
first file of every crawl is read before the second of any, so a partial run
still covers every year. manifest.json records each WET file's path, size,
SHA-256 and record counts.

Source: Common Crawl (https://commoncrawl.org), used under its Terms of Use;
the pages belong to their authors. Only word lists and counts derived from them
are distributed, never their text.

Standard library only:

  python tools/fetch_commoncrawl_zh.py --work <dir> [--per-crawl 5] [--first CC-MAIN-2020-05]
"""
from __future__ import annotations

import argparse
import gzip
import hashlib
import io
import json
import os
import time
import urllib.request
from pathlib import Path

BASE = "https://data.commoncrawl.org/"
COLLECTIONS = "https://index.commoncrawl.org/collinfo.json"
OPENER = urllib.request.build_opener(urllib.request.ProxyHandler({}))


def fetch(url: str, attempts: int = 6) -> bytes:
    for attempt in range(attempts):
        try:
            with OPENER.open(url, timeout=120) as response:
                return response.read()
        except OSError as error:
            if attempt == attempts - 1:
                raise
            wait = min(300, 10 * 2 ** attempt)
            print(f"  retry in {wait}s: {error}", flush=True)
            time.sleep(wait)
    raise AssertionError


class Hashing(io.RawIOBase):
    """Passes a response through while counting and hashing its bytes."""

    def __init__(self, raw) -> None:
        self.raw, self.size, self.digest = raw, 0, hashlib.sha256()

    def readable(self) -> bool: return True

    def readinto(self, buffer) -> int:
        data = self.raw.read(len(buffer))
        self.digest.update(data)
        self.size += len(data)
        buffer[:len(data)] = data
        return len(data)


def records(stream):
    """Yields (headers, body) for each WARC record of a decompressed WET stream."""
    while True:
        line = stream.readline()
        if not line:
            return
        if not line.startswith(b"WARC/"):
            continue
        headers = {}
        while True:
            line = stream.readline()
            if not line or line in (b"\r\n", b"\n"):
                break
            name, _, value = line.decode("utf-8", "replace").partition(":")
            headers[name.strip().lower()] = value.strip()
        yield headers, stream.read(int(headers.get("content-length", 0)))


def read_wet(path: str, target: Path) -> dict:
    """Streams one WET file and writes its Chinese records to target; returns its manifest entry."""
    for attempt in range(6):
        partial = target.with_suffix(".part")
        total = chinese = 0
        try:
            with OPENER.open(BASE + path, timeout=300) as response:
                expected = int(response.headers.get("Content-Length", 0))
                hashing = Hashing(response)
                with gzip.open(partial, "wt", encoding="utf-8", newline="\n", compresslevel=6) as out:
                    stream = gzip.GzipFile(fileobj=io.BufferedReader(hashing, 1 << 20))
                    for headers, body in records(stream):
                        if headers.get("warc-type") != "conversion":
                            continue
                        total += 1
                        languages = headers.get("warc-identified-content-language", "")
                        if languages.split(",")[0] != "zho":
                            continue
                        chinese += 1
                        out.write(json.dumps({"u": headers.get("warc-target-uri", ""), "d": headers.get("warc-date", ""),
                                              "t": body.decode("utf-8", "replace")}, ensure_ascii=False) + "\n")
                    stream.read()
            if expected and hashing.size != expected:
                raise OSError(f"short read: {hashing.size} of {expected} bytes")
            os.replace(partial, target)
            return {"path": path, "bytes": hashing.size, "sha256": hashing.digest.hexdigest(),
                    "records": total, "chinese": chinese}
        except (OSError, EOFError) as error:
            partial.unlink(missing_ok=True)
            if attempt == 5:
                raise
            wait = min(300, 10 * 2 ** attempt)
            print(f"  retry in {wait}s: {error}", flush=True)
            time.sleep(wait)
    raise AssertionError


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--work", type=Path, required=True)
    parser.add_argument("--per-crawl", type=int, default=5)
    parser.add_argument("--first", default="CC-MAIN-2020-05", help="the earliest crawl to read")
    parser.add_argument("--last", default="CC-MAIN-9999-99", help="the latest crawl to read")
    args = parser.parse_args()
    root = args.work / "cc_zh"
    root.mkdir(parents=True, exist_ok=True)
    crawls = sorted(item["id"] for item in json.loads(fetch(COLLECTIONS)) if args.first <= item["id"] <= args.last)
    print(len(crawls), "crawls:", crawls[0], "to", crawls[-1], flush=True)

    chosen: dict[str, list[tuple[int, str]]] = {}
    for crawl in crawls:
        paths = gzip.decompress(fetch(f"{BASE}crawl-data/{crawl}/wet.paths.gz")).decode().split()
        chosen[crawl] = [(index, paths[index]) for index in
                         sorted({int((part + 0.5) * len(paths) / args.per_crawl) for part in range(args.per_crawl)})]

    manifest_path = root / "manifest.json"
    manifest = json.loads(manifest_path.read_text(encoding="utf-8")) if manifest_path.exists() else {}
    started, done_bytes = time.monotonic(), 0
    for part in range(args.per_crawl):
        for crawl in crawls:
            if part >= len(chosen[crawl]):
                continue
            index, path = chosen[crawl][part]
            target = root / crawl / f"{index:05d}.jsonl.gz"
            if target.exists() and path in manifest:
                continue
            target.parent.mkdir(exist_ok=True)
            entry = read_wet(path, target)
            manifest[path] = dict(entry, crawl=crawl, output=str(target.relative_to(root)).replace("\\", "/"))
            manifest_path.write_text(json.dumps(manifest, indent=1) + "\n", encoding="utf-8", newline="\n")
            done_bytes += entry["bytes"]
            rate = done_bytes / max(1e-6, time.monotonic() - started) / 1e6
            print(f"{len(manifest)}/{sum(map(len, chosen.values()))} {crawl} #{index}: {entry['bytes'] / 1e6:.0f} MB, "
                  f"{entry['chinese']}/{entry['records']} Chinese, {target.stat().st_size / 1e6:.1f} MB kept, {rate:.1f} MB/s", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
