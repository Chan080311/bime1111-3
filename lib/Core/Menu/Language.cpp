#include "Menu/Language.h"
#include "Util/Csv.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <unordered_map>

namespace {

std::string toLowerAscii(std::string_view text) {
    std::string out(text);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

int columnIndexFor(Language lang) {
    // CSV header: code,cat_zh,name_zh,cat_en,name_en,cat_ja,name_ja,cat_ko,name_ko,
    //             cat_de,name_de,cat_es,name_es,cat_th,name_th,cat_vi,name_vi,cat_id,name_id
    switch (lang) {
        case Language::ZhTw: return 1;
        case Language::En:   return 3;
        case Language::Ja:   return 5;
        case Language::Ko:   return 7;
        case Language::De:   return 9;
        case Language::Es:   return 11;
        case Language::Th:   return 13;
        case Language::Vi:   return 15;
        case Language::Id:   return 17;
    }
    return 1;
}

struct TranslatedText {
    std::string category;
    std::string name;
};

}  // namespace

const std::vector<LanguageInfo>& supportedLanguages() {
    static const std::vector<LanguageInfo> kLangs = {
        {Language::ZhTw, "zh", "Traditional Chinese (zh)"},
        {Language::En,   "en", "English (en)"},
        {Language::Ja,   "ja", "Japanese (ja)"},
        {Language::Ko,   "ko", "Korean (ko)"},
        {Language::De,   "de", "German (de)"},
        {Language::Es,   "es", "Spanish (es)"},
        {Language::Th,   "th", "Thai (th)"},
        {Language::Vi,   "vi", "Vietnamese (vi)"},
        {Language::Id,   "id", "Indonesian (id)"}
    };
    return kLangs;
}

bool parseLanguageCode(std::string_view token, Language& out) {
    const std::string lower = toLowerAscii(token);
    if (lower == "zh" || lower == "zh-tw" || lower == "zh_tw" || lower == "tw") {
        out = Language::ZhTw;
        return true;
    }
    if (lower == "en") { out = Language::En; return true; }
    if (lower == "ja" || lower == "jp") { out = Language::Ja; return true; }
    if (lower == "ko" || lower == "kr") { out = Language::Ko; return true; }
    if (lower == "de") { out = Language::De; return true; }
    if (lower == "es") { out = Language::Es; return true; }
    if (lower == "th") { out = Language::Th; return true; }
    if (lower == "vi" || lower == "vn") { out = Language::Vi; return true; }
    if (lower == "id") { out = Language::Id; return true; }
    return false;
}

std::string languageCode(Language lang) {
    for (const auto& info : supportedLanguages()) {
        if (info.lang == lang) return info.code;
    }
    return "zh";
}

Menu translateMenu(int restaurantId, const Menu& baseMenu, Language lang,
                   const std::string& i18nDir) {
    // data/menus/ is already in Traditional Chinese, and it is the source of
    // truth: never replace it (or a menu from a test's loader) with the i18n copy.
    if (lang == Language::ZhTw || baseMenu.empty()) return baseMenu;
    const std::string path = i18nDir + "/" + std::to_string(restaurantId) + ".csv";
    std::ifstream file(path);
    if (!file) return baseMenu;

    std::string line;
    if (!std::getline(file, line)) return baseMenu;  // skip header

    const std::size_t col = static_cast<std::size_t>(columnIndexFor(lang));
    std::unordered_map<std::string, TranslatedText> translations;

    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const auto fields = csv::splitLine(line);
        if (fields.size() <= col + 1) continue;
        const std::string code = normalizeItemCode(fields[0]);
        if (!fields[col].empty() && !fields[col + 1].empty()) {
            translations[code] = TranslatedText{fields[col], fields[col + 1]};
        }
    }

    if (translations.empty()) return baseMenu;

    std::vector<MenuItem> updated = baseMenu.items();
    for (auto& item : updated) {
        const auto it = translations.find(item.code);
        if (it != translations.end()) {
            item.category = it->second.category;
            item.name = it->second.name;
        }
    }
    return Menu(updated);
}
