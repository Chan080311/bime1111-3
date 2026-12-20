#include "DeliveryApp.h"
#include "GetRestaurantData.h"
#include "Kiosk.h"
#include "Menu/GetMenuData.h"
#include "Menu/Language.h"
#include "Util/Csv.h"
#include "Util/TextWidth.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <random>
#include <regex>
#include <set>
#include <sstream>
#include <string>
#include <system_error>

namespace {

namespace fs = std::filesystem;

// A temporary data/menus_i18n folder, removed with everything in it.
class TemporaryI18nDir {
public:
    TemporaryI18nDir() {
        std::random_device random;
        for (int attempt = 0; attempt < 16; ++attempt) {
            dir_ = fs::temp_directory_path() / ("foodpanda-i18n-" + std::to_string(random()));
            if (fs::create_directory(dir_)) return;
        }
        throw std::runtime_error("Cannot create a temporary folder");
    }
    ~TemporaryI18nDir() {
        std::error_code ignored;
        fs::remove_all(dir_, ignored);
    }
    TemporaryI18nDir(const TemporaryI18nDir&) = delete;
    TemporaryI18nDir& operator=(const TemporaryI18nDir&) = delete;

    std::string path() const { return dir_.string(); }
    void write(int id, const std::string& contents) const {
        std::ofstream(dir_ / (std::to_string(id) + ".csv"), std::ios::binary) << contents;
    }

private:
    fs::path dir_;
};

constexpr char kHeader[] =
    "code,cat_zh,name_zh,cat_en,name_en,cat_ja,name_ja,cat_ko,name_ko,cat_de,name_de,"
    "cat_es,name_es,cat_th,name_th,cat_vi,name_vi,cat_id,name_id\n";

std::string row(const std::string& code, const std::string& category, const std::string& name) {
    std::string line = code;
    for (int k = 0; k < 9; ++k) line += "," + category + "," + name;
    return line + "\n";
}

Menu baseMenu() {
    return Menu({{"A1", "Rice", "Base rice", 35, false, {"veg"}},
                 {"A2", "Rice", "Base chop", 90, true, {"hot"}},
                 {"B1", "Soup", "Base soup", 25, false, {}}});
}

std::string render(const DeliveryApp& app) {
    std::ostringstream out;
    app.render(out);
    return std::regex_replace(out.str(), std::regex("\x1B\\[[0-?]*[ -/]*[@-~]"), "");
}

TEST(LanguageTest, ParsesCodesAndAliasesIgnoringCase) {
    Language lang = Language::ZhTw;
    EXPECT_TRUE(parseLanguageCode("EN", lang));
    EXPECT_EQ(lang, Language::En);
    EXPECT_TRUE(parseLanguageCode("jp", lang));
    EXPECT_EQ(lang, Language::Ja);
    EXPECT_TRUE(parseLanguageCode("zh-TW", lang));
    EXPECT_EQ(lang, Language::ZhTw);

    lang = Language::Ko;
    EXPECT_FALSE(parseLanguageCode("fr", lang));
    EXPECT_FALSE(parseLanguageCode("", lang));
    EXPECT_EQ(lang, Language::Ko);  // Left alone on failure.

    ASSERT_EQ(supportedLanguages().size(), 9u);
    for (const auto& info : supportedLanguages()) {
        Language parsed = Language::ZhTw;
        EXPECT_TRUE(parseLanguageCode(info.code, parsed)) << info.code;
        EXPECT_EQ(parsed, info.lang);
        EXPECT_EQ(languageCode(info.lang), info.code);
    }
}

TEST(LanguageTest, TranslatesNamesAndCategoriesButKeepsPricesAndFlags) {
    TemporaryI18nDir dir;
    dir.write(101, std::string(kHeader) + row("a1", "Fan", "Translated rice") + row("A2", "Fan", "Translated chop"));

    const Menu menu = translateMenu(101, baseMenu(), Language::En, dir.path());
    ASSERT_EQ(menu.items().size(), 3u);
    const MenuItem* rice = menu.find("A1");
    ASSERT_NE(rice, nullptr);
    EXPECT_EQ(rice->name, "Translated rice");
    EXPECT_EQ(rice->category, "Fan");
    EXPECT_EQ(rice->price, 35);
    EXPECT_EQ(rice->tags, (std::vector<std::string>{"veg"}));
    EXPECT_TRUE(menu.find("A2")->soldOut);
    EXPECT_EQ(menu.find("A2")->price, 90);
    EXPECT_EQ(menu.find("B1")->name, "Base soup");  // No translation: unchanged.
}

TEST(LanguageTest, DefaultLanguageAndMissingFilesKeepTheBaseMenu) {
    TemporaryI18nDir dir;
    dir.write(101, std::string(kHeader) + row("A1", "Fan", "Translated rice"));

    EXPECT_EQ(translateMenu(101, baseMenu(), Language::ZhTw, dir.path()).find("A1")->name, "Base rice");
    EXPECT_EQ(translateMenu(999, baseMenu(), Language::En, dir.path()).find("A1")->name, "Base rice");
    EXPECT_TRUE(translateMenu(101, Menu{}, Language::En, dir.path()).empty());
}

TEST(LanguageTest, SkipsShortRowsAndEmptyTranslations) {
    TemporaryI18nDir dir;
    dir.write(101, std::string(kHeader) + "A1,Fan,Only zh\r\n" + "B1,,,,\r\n\r\n");
    const Menu menu = translateMenu(101, baseMenu(), Language::En, dir.path());
    EXPECT_EQ(menu.find("A1")->name, "Base rice");
    EXPECT_EQ(menu.find("B1")->name, "Base soup");
}

class KioskLanguageTest : public testing::Test {
protected:
    DeliveryApp app{getRestaurantData(), 5};
    Kiosk kiosk{app, [](int id) { return getMenuDataOrEmpty(menuPathFor(id)); }};
};

TEST_F(KioskLanguageTest, SwitchingLanguageOnTheMenuKeepsTheCart) {
    ASSERT_TRUE(kiosk.handle("107"));
    const std::string chineseName = app.session().menu().find("A1")->name;
    ASSERT_TRUE(kiosk.handle("A1x2"));

    ASSERT_TRUE(kiosk.handle("LANG EN"));
    EXPECT_EQ(kiosk.message(), "Language switched to: en");
    EXPECT_EQ(app.language(), Language::En);
    EXPECT_EQ(app.page(), DeliveryApp::Page::Menu);
    EXPECT_NE(app.session().menu().find("A1")->name, chineseName);
    EXPECT_EQ(app.session().menu().find("A1")->price, 35);
    EXPECT_EQ(app.session().cart().itemCount(), 2);

    ASSERT_TRUE(kiosk.handle("lang zh"));
    EXPECT_EQ(app.session().menu().find("A1")->name, chineseName);
    EXPECT_EQ(app.session().cart().itemCount(), 2);
}

TEST_F(KioskLanguageTest, RejectsBadLanguageCommands) {
    ASSERT_TRUE(kiosk.handle("lang"));
    EXPECT_EQ(kiosk.message(), "Use: lang zh|en|ja|ko|de|es|th|vi|id");
    ASSERT_TRUE(kiosk.handle("lang en ja"));
    EXPECT_EQ(kiosk.message(), "Use: lang zh|en|ja|ko|de|es|th|vi|id");
    ASSERT_TRUE(kiosk.handle("lang fr"));
    EXPECT_EQ(kiosk.message(), "Unknown language. Try: zh, en, ja, ko, de, es, th, vi, id");
    EXPECT_EQ(app.language(), Language::ZhTw);
}

TEST_F(KioskLanguageTest, LanguageCommandWorksOnTheSpinner) {
    ASSERT_TRUE(kiosk.handle("spin"));
    ASSERT_EQ(app.page(), DeliveryApp::Page::Spin);
    ASSERT_TRUE(kiosk.handle("lang en"));
    EXPECT_EQ(kiosk.message(), "Language switched to: en");
    EXPECT_EQ(app.language(), Language::En);
    EXPECT_EQ(app.page(), DeliveryApp::Page::Spin);
    ASSERT_FALSE(app.spinChoices().empty());
    const auto& choice = app.spinChoices().front();
    EXPECT_EQ(choice.item.name,
              translateMenu(choice.restaurant.id, getMenuDataOrEmpty(menuPathFor(choice.restaurant.id)),
                            Language::En).find(choice.item.code)->name);
}

// Every real menu, in every language and both color modes, fits the configured screen width.
TEST(LanguageDataTest, EveryTranslatedMenuFitsTheScreen) {
    for (const bool color : {false, true}) {
        DeliveryApp app(getRestaurantData(), 8, color);
        Kiosk kiosk(app, [](int id) { return getMenuDataOrEmpty(menuPathFor(id)); });
        for (const auto& info : supportedLanguages()) {
            ASSERT_TRUE(kiosk.handle("lang " + info.code));
            for (const auto& restaurant : app.data().getFilteredAndSorted()) {
                SCOPED_TRACE(info.code + " " + std::to_string(restaurant.id));
                ASSERT_TRUE(kiosk.handle(std::to_string(restaurant.id)));
                ASSERT_EQ(app.page(), DeliveryApp::Page::Menu);
                std::istringstream rows(render(app));
                for (std::string line; std::getline(rows, line);) {
                    SCOPED_TRACE(line);
                    const int width = text::displayWidth(line);
                    EXPECT_LE(width, ui::kWidth);
                    if (line.compare(0, 2, "\xE2\x94") == 0) {
                        EXPECT_EQ(width, ui::kWidth);
                    }
                }
                ASSERT_TRUE(kiosk.handle("b"));
            }
        }
    }
}

// Each data/menus_i18n file matches data/menus: same codes, every cell filled.
TEST(LanguageDataTest, TranslationFilesMatchTheMenus) {
    for (const auto& entry : fs::directory_iterator("data/menus_i18n")) {
        SCOPED_TRACE(entry.path().string());
        const int id = std::stoi(entry.path().stem().string());
        const Menu menu = getMenuDataOrEmpty(menuPathFor(id));
        EXPECT_FALSE(menu.empty()) << "translation for a restaurant without a menu";

        std::ifstream file(entry.path());
        std::string line;
        ASSERT_TRUE(std::getline(file, line));
        if (!line.empty() && line.back() == '\r') line.pop_back();
        EXPECT_EQ(line + "\n", kHeader);
        std::set<std::string> codes;
        while (std::getline(file, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            const auto fields = csv::splitLine(line);
            ASSERT_EQ(fields.size(), 19u) << line;
            for (const auto& field : fields) EXPECT_FALSE(field.empty()) << line;
            EXPECT_TRUE(codes.insert(normalizeItemCode(fields[0])).second) << "duplicate " << fields[0];
            EXPECT_NE(menu.find(fields[0]), nullptr) << "unknown code " << fields[0];
        }
        EXPECT_EQ(codes.size(), menu.items().size());
    }
}

}  // namespace
