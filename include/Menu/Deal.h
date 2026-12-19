/**
 * @file Deal.h
 * @brief Set-meal deals: dishes sold together for less (final project).
 *
 * A restaurant may list its deals in data/deals/<id>.csv (UTF-8, header first):
 * @verbatim
   code,name,items,price
   S1,Pork rice set,A1+B1+C2,70
   @endverbatim
 * items are menu codes joined by '+'. A deal is added to the menu as one more
 * dish in the "Set meals" category, so it is ordered like any other dish (S1).
 */
#ifndef FOODPANDA_MENU_DEAL_H
#define FOODPANDA_MENU_DEAL_H

#include "Menu/Menu.h"

#include <string>
#include <vector>

/// @brief Dishes sold together for one price.
struct Deal {
    std::string code;                ///< Like S1; letters then digits.
    std::string name;                ///< Shown on the menu.
    std::vector<std::string> items;  ///< Menu codes of the dishes in the deal.
    int price = 0;                   ///< What the customer pays for the deal.
};

/// Category that deals are shown under on the menu.
constexpr const char* kSetMealCategory = "Set meals";

/// @return The deal file of restaurant @p restaurantId inside @p directory.
std::string dealPathFor(int restaurantId, const std::string& directory = "data/deals");

/**
 * @brief Reads the deal file at @p path; a missing file gives no deals.
 * @throws std::runtime_error if the file exists but a line is invalid;
 *         the message names the file and the line number.
 */
std::vector<Deal> getDealsOrEmpty(const std::string& path);

/// @return The usual price of @p deal on @p menu: the sum of its dishes.
int dealValue(const Deal& deal, const Menu& menu);

/**
 * @brief Adds each usable deal to @p menu as a dish in kSetMealCategory.
 *
 * A deal is skipped if its code is already on the menu or one of its dishes is
 * not. It is sold out if any of its dishes is, tagged "veg" if all of them are
 * and "hot" if any of them is. Its name lists its dishes, like "Pork rice set
 * (A1+B1+C2)".
 */
Menu withDeals(const Menu& menu, const std::vector<Deal>& deals);

#endif
