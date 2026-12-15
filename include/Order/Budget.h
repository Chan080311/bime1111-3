/**
 * @file Budget.h
 * @brief Budget recommendation: "I have $150, what should I eat?" (final project).
 *
 * The customer types `combo 150` (optionally `veg` or `mild`) on the menu page.
 * The kiosk picks a set meal: at most one dish from each category, never sold-out
 * dishes, and a total that does not go over the budget. Among those sets it prefers
 *   1. more categories (a main + a soup + a drink beats two mains), then
 *   2. spending more of the budget (the fullest meal the money allows).
 * This is a multiple-choice knapsack problem, solved with dynamic programming.
 */
#ifndef FOODPANDA_ORDER_BUDGET_H
#define FOODPANDA_ORDER_BUDGET_H

#include "Menu/Menu.h"

#include <optional>
#include <string>
#include <vector>

/// Largest budget accepted, in dollars (keeps the table small).
constexpr int kMaxBudget = 10000;

/// @brief Which dishes the customer allows in the recommendation.
struct BudgetFilter {
    bool vegetarianOnly = false;  ///< Only dishes tagged "veg".
    bool noSpicy = false;         ///< No dishes tagged "hot".
};

/// @brief A recommended set meal.
struct BudgetPick {
    std::vector<const MenuItem*> items;  ///< In menu order; point into the Menu.
    int total = 0;                       ///< Sum of the prices, <= the budget.
    /// @return The order code to add the set, like "A2 B1 C1".
    std::string orderCode() const;
};

/// @return true if @p item may be recommended under @p filter (and is not sold out).
bool allowedByFilter(const MenuItem& item, const BudgetFilter& filter);

/**
 * @brief Recommends the best set meal from @p menu within @p budget.
 * @param budget In dollars, 0..kMaxBudget.
 * @return The set, or std::nullopt if no allowed dish fits the budget.
 *         The pointers stay valid as long as @p menu is not changed.
 * @throws std::invalid_argument if @p budget is outside 0..kMaxBudget.
 */
std::optional<BudgetPick> recommendWithinBudget(const Menu& menu, int budget,
                                                const BudgetFilter& filter = {});

#endif
