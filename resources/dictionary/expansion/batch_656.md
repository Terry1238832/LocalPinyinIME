# 批次 656：重复的语气词 ee（额额、呃呃）

- 条数：2；first_party_manual_patch。
- 权重：ee 额额 7600，ee 呃呃 7500。参考层（rime-pinyin-simp）把“哦哦”记在 ee 下（哦的文读 é），频率 6782，ee 首选成了“哦哦”；7000 时语言模型仍把“哦哦”排第一。“哦哦”保留在候选里。
- 流程：merge_lexicon_batch.py（以留出句子为排除清单）→ 全量评测。
- 冻结 SHA-256：见 `lexicon_batch_656.json`。
- 测量见 `docs/CONTEXT_MODEL.md` 的“能拼出来的错字也纠正，几处怪结果（1.18.0）”。
