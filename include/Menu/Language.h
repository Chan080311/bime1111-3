/**
 * @file Language.h
 * @brief Menu languages: the `lang` command and the `--lang` option.
 *
 * Translations live in data/menus_i18n/<id>.csv with the header
 * code,cat_zh,name_zh,cat_en,name_en,...,cat_id,name_id. A dish that has no
 * translation keeps the name and category from data/menus/<id>.csv.
 */
#ifndef FOODPANDA_MENU_LANGUAGE_H
#define FOODPANDA_MENU_LANGUAGE_H

#include "Menu/Menu.h"

#include <string>
#include <string_view>
#include <vector>

/// The languages a menu can be shown in.
enum class Language { ZhTw, En, Ja, Ko, De, Es, Th, Vi, Id };

/// @brief One supported language: its value, its short code and a label.
struct LanguageInfo {
    Language lang;
    std::string code;   ///< Like "en".
    std::string label;  ///< Like "English (en)".
};

/// @return Every supported language, in the column order of the i18n files.
const std::vector<LanguageInfo>& supportedLanguages();

/**
 * @brief Parses a language code such as "en", "JA" or "zh-tw".
 * @param out Set to the language when the code is known; left alone otherwise.
 * @return true if @p token names a supported language.
 */
bool parseLanguageCode(std::string_view token, Language& out);

/// @return The short code of @p lang, like "en".
std::string languageCode(Language lang);

/**
 * @brief Returns @p baseMenu with names and categories in @p lang.
 *
 * Prices, sold-out flags and tags always come from @p baseMenu. When the
 * translation file is missing, or a dish has no entry for @p lang, the dish
 * keeps its original text.
 */
Menu translateMenu(int restaurantId, const Menu& baseMenu, Language lang,
                   const std::string& i18nDir = "data/menus_i18n");

#endif
