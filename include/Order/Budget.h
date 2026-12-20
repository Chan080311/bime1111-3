/**
 * @file Budget.h
 * @brief Budget recommendation: "We have $300 for 2, what should we eat?" (final project).
 *
 * The customer types `combo 300` on the menu page, optionally with `for 2`
 * (people), `veg` or `mild`. The kiosk picks one meal per person:
 * - A meal has at most one dish from each category, or a set-meal deal (see
 *   Menu/Deal.h) plus dishes from the categories the deal does not cover.
 * - Sold-out dishes are never picked, and the total stays within the budget.
 * Among those choices it prefers
 *   1. more categories in all (everyone gets a main + a soup + a side), then
 *   2. more food value: the dishes' usual prices, so a deal that gives more
 *      food for the same money wins, then
 *   3. paying less.
 * This is a multiple-choice knapsack problem, solved with dynamic programming:
 * first the best meal for one person at every exact price, then the best way
 * to give one of those meals to each person.
 */
#ifndef FOODPANDA_ORDER_BUDGET_H
#define FOODPANDA_ORDER_BUDGET_H

#include "Menu/Deal.h"
#include "Menu/Menu.h"

#include <optional>
#include <string>
#include <vector>

/// Largest budget accepted, in dollars (keeps the table small).
constexpr int kMaxBudget = 10000;
/// Most people one recommendation can feed.
constexpr int kMaxPeople = 6;

/// @brief Which dishes the customer allows in the recommendation.
struct BudgetFilter {
    bool vegetarianOnly = false;  ///< Only dishes tagged "veg".
    bool noSpicy = false;         ///< No dishes tagged "hot".
};

/// @brief A recommended order: one meal for each person.
struct BudgetPick {
    std::vector<std::vector<const MenuItem*>> meals;  ///< One per person; point into the Menu.
    std::vector<const MenuItem*> items;               ///< Every meal's dishes, person by person.
    int total = 0;  ///< What the customer pays, <= the budget.
    int value = 0;  ///< The usual price of all the dishes, deals counted dish by dish.

    /// @return value - total: what the deals save.
    int saved() const { return value - total; }
    /// @return The order code to add everything, like "A2x2 B1 S1".
    std::string orderCode() const;
};

/// @return true if @p item may be recommended under @p filter (and is not sold out).
bool allowedByFilter(const MenuItem& item, const BudgetFilter& filter);

/**
 * @brief Recommends the best meals from @p menu within @p budget.
 * @param menu The menu, with any deals already added by withDeals().
 * @param deals The restaurant's deals; deals missing from @p menu are ignored.
 * @param people How many meals to pick, 1..kMaxPeople.
 * @return The meals, or std::nullopt if not every person can get a dish within
 *         the budget. The pointers stay valid as long as @p menu is not changed.
 * @throws std::invalid_argument if @p budget is outside 0..kMaxBudget or
 *         @p people is outside 1..kMaxPeople.
 */
std::optional<BudgetPick> recommendWithinBudget(const Menu& menu, int budget,
                                                const BudgetFilter& filter = {},
                                                const std::vector<Deal>& deals = {}, int people = 1);

#endif
