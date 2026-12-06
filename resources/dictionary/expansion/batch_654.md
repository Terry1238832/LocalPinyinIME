# 批次 654：2020–2025 网络流行语、热词与作品名

- 条数：101；first_party_individually_authored。
- 权重：6000 / 5500 / 5000 分别 84 / 3 / 14 条。
- 含多音字的 65 个词与其余词一起按字记录在 `batch654_pronunciation_review.tsv`，按语境复核；一名 AI 作者，不声称独立人工语言学审校。
- 来源：作者自拟，按年份列在 `batch654_draft.txt`；无第三方词库、无测试集取词。
- 作品名（如 唔西迪西、葬送的芙莉莲、鸣潮）按用户要求收录；与常用词同音时用 5000，常用词仍排第一。
- 流程：make_batch → merge_lexicon_batch.py（以全部评测集为排除清单）→ 全量评测。
- 冻结 SHA-256：`2a38ea6639fff3bbafda5d72921caa10fa869f3b8d3391ec1381aecb3b4dda70`。
- 可打出清单：`probes/batch654_probe.tsv`。
- 方法、测量和对其他输入的影响见 `docs/lexicon-2020-2026-words.md`。
