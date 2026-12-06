# 批次 655：2020–2026 网页中出现、词库缺少的词语（Common Crawl 统计后人工挑选）

- 条数：387；first_party_selected_from_web_counts。
- 权重：6000 / 5500 / 5000 分别 170 / 0 / 217 条。
- 含多音字的 171 个词与其余词一起按字记录在 `batch655_pronunciation_review.tsv`，按语境复核；一名 AI 作者，不声称独立人工语言学审校。
- 来源：Common Crawl 2020–2026 中文网页统计出的候选，作者逐条挑选并标注拼音；只收词语本身，不含网页文字、地址或计数。下载清单见 `batch655_commoncrawl_manifest.json`。
- 挑选记录（含被拒类别）见 `batch655_draft.txt`；方法见 `tools/find_new_words.py`。
- 流程：make_batch → merge_lexicon_batch.py（以全部评测集为排除清单）→ 全量评测。
- 冻结 SHA-256：`a053db20bb1bd61f34ff6830e8d9a49bb874cc7d00a2f8a3a0503a2b0d132999`。
- 可打出清单：`probes/batch655_probe.tsv`。
- 方法、测量和对其他输入的影响见 `docs/lexicon-2020-2026-words.md`。
