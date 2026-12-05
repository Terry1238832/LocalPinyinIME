"""Phrases never preferred or offered from the chat phrase tables.

Shared by tools/build_phrase_counts.py (building the tables from chat text)
and tools/filter_phrase_initials.py (applying the list to the shipped
phrase_initials_zh.tsv without the chat text). A phrase is unwanted when it
contains any of these: insults and obscenities, and sexual remarks that would
otherwise lead a short string of initials (xhd: 胸好大, spz: 死胖子).
"""
from __future__ import annotations

UNWANTED = (
    # 0.12 list.
    "傻逼", "煞笔", "傻b", "妈的", "你妈", "尼玛", "泥马", "他妈", "特么", "草泥马", "贱人", "婊", "鸡巴", "屌", "屄", "操你", "日你", "滚蛋",
    "去死", "脑残", "智障", "狗日", "王八蛋", "混蛋", "变态", "骚货", "约炮", "做爱", "睡你", "关你屁事", "放屁", "屁事", "傻叉", "二逼", "牛逼",
    "装逼", "逗逼", "苦逼", "傻子", "白痴",
    # 1.14: sexual remarks and insults that led two- and three-letter initials.
    "大胸", "胸大", "胸好大", "胸很大", "没胸", "没有胸", "平胸", "丰胸", "撸一发", "撸一管", "撸管", "撸多了", "少撸", "大撸", "小撸",
    "床上运动", "来我床上", "床上等你", "床上等我", "舔比", "啪啪啪", "死胖子", "死胖纸",
    # 1.16: what LCCC-large (Tieba, Douban and more) put first for initials.
    "垃圾狗", "狗东西", "个废物", "也是垃圾", "可以滚了", "滚一边", "胸不错", "胸不够大", "胸比你大", "胸太小", "看胸", "减胸",
    "边哄边啪", "看过啪", "我床上", "你床上", "撸多",
)


def unwanted(phrase: str) -> bool:
    return any(word in phrase for word in UNWANTED)
