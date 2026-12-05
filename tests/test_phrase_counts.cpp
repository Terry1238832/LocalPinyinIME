#include "test_common.h"
#include "../src/engine/phrase_counts.h"
#include "../src/engine/pinyin_engine.h"
#include "../src/engine/traditional_chars.h"

#include <algorithm>
#include <array>
#include <string>

namespace {

std::filesystem::path executable_directory() {
    std::array<wchar_t, MAX_PATH> path{};
    const DWORD size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    return size == 0 || size >= path.size() ? std::filesystem::current_path()
                                            : std::filesystem::path(path.data()).parent_path();
}

}  // namespace

// The packaged chat phrase counts order a short phrase typed on its own: the
// reading people send moves ahead of the lexicon's, but not after other text,
// not for a single character, and not past a deliberately frequent word.
int main() {
    const auto root = use_temp_user_lexicon_override();
    const auto resources = executable_directory();

    localpinyin::PhraseCounts counts;
    REQUIRE_TRUE(counts.load((resources / L"dictionary" / L"phrase_zh.lm").wstring()));
    REQUIRE_TRUE(counts.level(L"你猜") > counts.level(L"你才"));
    REQUIRE_EQ(counts.level(L"囧囧囧囧囧囧"), 0);

    localpinyin::PhraseCounts missing;
    REQUIRE_TRUE(!missing.load((root / L"absent_phrase_zh.lm").wstring()));
    REQUIRE_EQ(missing.level(L"你猜"), 0);

    localpinyin::InitialPhrases phrases;
    REQUIRE_TRUE(phrases.load((resources / L"dictionary" / L"phrase_initials_zh.tsv").wstring()));
    REQUIRE_TRUE(!phrases.lookup(L"hd").empty());
    REQUIRE_TRUE(phrases.lookup(L"zzzzzzzzzzzz").empty());
    // a, e and o may stand for a character without an initial; i, u and v
    // begin no syllable.
    REQUIRE_TRUE(!phrases.lookup(L"zmza").empty());
    REQUIRE_TRUE(phrases.lookup(L"uuuu").empty());

    localpinyin::PinyinEngine engine(localpinyin::DictionaryLoadMode::Empty);
    REQUIRE_TRUE(engine.load_dictionary_resource_directory(resources.wstring(), (root / L"user_lexicon.tsv").wstring()));
    REQUIRE_EQ(engine.lookup(L"nicai", L"").front().text, std::wstring(L"你猜"));
    REQUIRE_EQ(engine.lookup(L"meiguo", L"").front().text, std::wstring(L"美国"));
    REQUIRE_EQ(engine.lookup(L"zhifu", L"").front().text, std::wstring(L"支付"));
    REQUIRE_EQ(engine.lookup(L"ta", L"").front().text, std::wstring(L"他"));

    // Sentences typed as initials read like any other, and a syllable being
    // typed is not mistaken for initials.
    REQUIRE_EQ(engine.lookup(L"wzdl", L"").front().text, std::wstring(L"我知道了"));
    REQUIRE_EQ(engine.lookup(L"wxhn", L"").front().text, std::wstring(L"我喜欢你"));
    REQUIRE_EQ(engine.lookup(L"wok", L"").front().text, std::wstring(L"我看"));
    REQUIRE_EQ(engine.lookup(L"zh", L"").front().text, std::wstring(L"这"));
    REQUIRE_EQ(engine.lookup(L"ppt", L"").front().text, std::wstring(L"PPT"));
    REQUIRE_EQ(engine.lookup(L"tlpl", L"").front().text, std::wstring(L"太离谱了"));
    // 吗 is far commoner than 么 in chat.
    REQUIRE_EQ(engine.lookup(L"nichilema", L"").front().text, std::wstring(L"你吃了吗"));
    // Runs of initials that people send as clauses are pieces of a longer
    // sentence, though the whole input is not in the table.
    REQUIRE_TRUE(phrases.lookup(L"hdlxxgx").empty());
    REQUIRE_EQ(engine.lookup(L"hdlxxgx", L"").front().text, std::wstring(L"好多了谢谢关心"));
    REQUIRE_TRUE(phrases.lookup(L"wmzhcq").empty());
    REQUIRE_EQ(engine.lookup(L"wmzhcq", L"").front().text, std::wstring(L"我们坐火车去"));

    // Unwanted phrases (tools/phrase_filters.py) never lead short initials.
    REQUIRE_EQ(engine.lookup(L"xhd", L"").front().text.find(L"胸"), std::wstring::npos);
    REQUIRE_TRUE(engine.lookup(L"spz", L"").front().text != L"死胖子");

    // Spelled syllables, then initials: a lone n or m is the next syllable's
    // start, not 嗯 or 呒, and a few initials finish the sentence.
    REQUIRE_EQ(engine.lookup(L"nihaom", L"").front().text, std::wstring(L"你好吗"));
    REQUIRE_EQ(engine.lookup(L"nizaiganm", L"").front().text, std::wstring(L"你在干嘛"));
    REQUIRE_EQ(engine.lookup(L"chifanlm", L"").front().text, std::wstring(L"吃饭了吗"));
    REQUIRE_EQ(engine.lookup(L"zaigansm", L"").front().text, std::wstring(L"在干什么"));
    REQUIRE_EQ(engine.lookup(L"wozaijiadn", L"").front().text, std::wstring(L"我在家等你"));
    REQUIRE_EQ(engine.lookup(L"m", L"").front().text, std::wstring(L"呒"));
    REQUIRE_EQ(engine.lookup(L"nin", L"").front().text, std::wstring(L"您"));
    // One slip that spells a common word is corrected, not read as initials:
    // xiagn is 想 (xiang), not 下给你; dropping or adding a last letter is
    // what initials look like, so nihaom stays 你好吗.
    REQUIRE_EQ(engine.lookup(L"xiagn", L"").front().text, std::wstring(L"想"));
    REQUIRE_EQ(engine.lookup(L"yidign", L"").front().text, std::wstring(L"一定"));

    // Initials with a character that has no initial: a, e and o stand for
    // 啊, 饿 and the like. A slip in a spelled word, or a syllable still being
    // typed, is not read that way.
    REQUIRE_EQ(engine.lookup(L"hjbja", L"").front().text, std::wstring(L"好久不见啊"));
    REQUIRE_EQ(engine.lookup(L"rhda", L"").front().text, std::wstring(L"人好多啊"));
    REQUIRE_EQ(engine.lookup(L"wydel", L"").front().text, std::wstring(L"我有点饿了"));
    REQUIRE_EQ(engine.lookup(L"zmza", L"").front().text, std::wstring(L"这么早啊"));
    REQUIRE_EQ(engine.lookup(L"kna", L"").front().text, std::wstring(L"看"));
    REQUIRE_EQ(engine.lookup(L"hqo", L"").front().text, std::wstring(L"好"));
    REQUIRE_EQ(engine.lookup(L"zho", L"").front().text, std::wstring(L"中"));

    // Past the first nine: every character read shi, none listed twice, and
    // the first syllable's characters after a sentence keep the rest typed.
    const auto shi = engine.lookup(L"shi", L"");
    const auto more_shi = engine.more_candidates(L"shi", shi);
    REQUIRE_TRUE(shi.size() + more_shi.size() > localpinyin::kMaxCandidateCount + 30);
    REQUIRE_TRUE(shi.size() + more_shi.size() <= localpinyin::kMaxListedCandidates);
    for (const auto& item : more_shi) {
        REQUIRE_EQ(item.consumed_pinyin, size_t{0});
        REQUIRE_TRUE(std::none_of(shi.begin(), shi.end(), [&](const auto& shown) { return shown.text == item.text; }));
    }
    REQUIRE_TRUE(std::any_of(more_shi.begin(), more_shi.end(), [](const auto& item) { return item.text == L"噬"; }));
    const auto ganma = engine.lookup(L"nizaiganma", L"");
    const auto more_sentence = engine.more_candidates(L"nizaiganma", ganma);
    const auto ni_character = std::find_if(more_sentence.begin(), more_sentence.end(), [](const auto& item) { return item.text == L"拟"; });
    REQUIRE_TRUE(ni_character != more_sentence.end());
    REQUIRE_EQ(ni_character->consumed_pinyin, size_t{2});
    REQUIRE_TRUE(engine.more_candidates(L"v1+1", engine.lookup(L"v1+1", L"")).empty());

    // Traditional-only characters are not on the first page; they are on the
    // later ones, after every simplified character.
    const auto me = engine.lookup(L"me", L"");
    REQUIRE_TRUE(me.size() >= 2 && me.back().text == L"嘸" && me[me.size() - 2].text == L"麼");
    for (const auto& [typed, traditional] : {std::pair{L"hou", L"後"}, {L"dui", L"對"}, {L"shuo", L"說"}}) {
        const auto first_page = engine.lookup(typed, L"");
        REQUIRE_TRUE(std::none_of(first_page.begin(), first_page.end(), [&](const auto& item) { return item.text == traditional; }));
        const auto later = engine.more_candidates(typed, first_page);
        const auto found = std::find_if(later.begin(), later.end(), [&](const auto& item) { return item.text == traditional; });
        REQUIRE_TRUE(found != later.end());
        REQUIRE_TRUE(std::all_of(found, later.end(), [](const auto& item) { return localpinyin::has_traditional_only_character(item.text); }));
    }

    // Typed key by key, initials read the same as decoded from scratch.
    localpinyin::PinyinEngine typed(localpinyin::DictionaryLoadMode::Empty);
    REQUIRE_TRUE(typed.load_dictionary_resource_directory(resources.wstring(), (root / L"user_lexicon.tsv").wstring()));
    const std::wstring sentence = L"mthyskbx";
    for (size_t length = 1; length < sentence.size(); ++length) typed.lookup(sentence.substr(0, length), L"");
    const auto stepped = typed.lookup(sentence, L"");
    const auto fresh = engine.lookup(sentence, L"");
    REQUIRE_TRUE(!fresh.empty() && stepped.size() == fresh.size());
    for (size_t index = 0; index < fresh.size(); ++index) REQUIRE_EQ(stepped[index].text, fresh[index].text);

    std::filesystem::remove_all(root);
    return 0;
}
