/**
 * @file Menu.h
 * @brief MenuItem and Menu: one restaurant's menu (new in the final project).
 */
#ifndef FOODPANDA_MENU_MENU_H
#define FOODPANDA_MENU_MENU_H

#include <string>
#include <string_view>
#include <vector>

/**
 * @brief One dish on a menu.
 */
struct MenuItem {
    std::string code;               ///< Letters then digits, like A1 or BB12; stored in upper case.
    std::string category;           ///< Displayed category heading and reporting group, like "Rice".
    std::string name;               ///< Not empty; may be in any language (UTF-8).
    int price = 0;                  ///< In dollars, >= 0.
    bool soldOut = false;           ///< Sold-out dishes are shown but cannot be ordered.
    std::vector<std::string> tags;  ///< Short labels such as "veg" or "hot".
    static constexpr int kDefaultStock = 100;
    static constexpr int kMaxStock = 999999;
    int stock = kDefaultStock;       ///< Physical portions remaining.
    std::vector<std::string> components = {}; ///< Derived set meal: component codes, including repeats.
};

/**
 * @brief The dishes of one restaurant, in menu order.
 */
class Menu {
public:
    /// An empty menu (a restaurant that has not set up its menu yet).
    Menu() = default;
    /**
     * @brief Stores a copy of the items, with their codes in upper case.
     * @throws std::invalid_argument if a code is not letters followed by digits,
     *         two codes are equal ignoring case, a name is empty, or a price is negative.
     */
    explicit Menu(const std::vector<MenuItem>& items);

    /**
     * @brief Finds a dish by code, ignoring case.
     * @return The dish, or nullptr if no dish has @p code. The pointer stays
     *         valid until the menu is assigned a new value.
     */
    const MenuItem* find(std::string_view code) const;
    /// @return Every dish, in menu order.
    const std::vector<MenuItem>& items() const { return items_; }
    /// @return true if the menu has no dishes.
    bool empty() const { return items_.empty(); }
    /// @return The categories in the order they first appear.
    std::vector<std::string> categories() const;

private:
    std::vector<MenuItem> items_;  ///< In menu order.
};

/// @return @p code in upper case (ASCII letters only).
std::string normalizeItemCode(std::string_view code);

/// @return true if @p code is 1 to 8 characters: letters, then digits (A1, bb12).
bool isItemCode(std::string_view code);

#endif
