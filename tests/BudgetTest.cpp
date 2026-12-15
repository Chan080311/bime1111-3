#include "Menu/Menu.h"
#include "Order/Budget.h"

#include <gtest/gtest.h>

#include <stdexcept>

namespace {

// Same dishes as data/menus/107.csv.
Menu lunchMenu() {
    return Menu({
        {"A1", "Rice", "Braised pork rice", 35, false, {}},
        {"A2", "Rice", "Chicken leg rice", 95, false, {"hot"}},
        {"A3", "Rice", "Pork chop rice", 90, true, {}},
        {"B1", "Soup", "Meatball soup", 30, false, {}},
        {"B2", "Soup", "Miso soup", 25, false, {"veg"}},
        {"C1", "Sides", "Blanched greens", 40, false, {"veg"}},
        {"C2", "Sides", "Braised egg", 15, false, {}},
    });
}

TEST(BudgetTest, PrefersOneDishFromEachCategoryThenSpendsAsMuchAsAllowed) {
    const Menu menu = lunchMenu();
    const auto pick = recommendWithinBudget(menu, 150);
    ASSERT_TRUE(pick);
    EXPECT_EQ(pick->orderCode(), "A2 B1 C2");
    EXPECT_EQ(pick->total, 140);
}

TEST(BudgetTest, NeverRecommendsSoldOutDishes) {
    const Menu menu = lunchMenu();
    const auto pick = recommendWithinBudget(menu, 90);
    ASSERT_TRUE(pick);
    for (const MenuItem* item : pick->items) EXPECT_FALSE(item->soldOut);
}

TEST(BudgetTest, VegetarianAndMildFiltersUseTheMenuTags) {
    const Menu menu = lunchMenu();
    const auto veg = recommendWithinBudget(menu, 150, {true, false});
    ASSERT_TRUE(veg);
    EXPECT_EQ(veg->orderCode(), "B2 C1");
    EXPECT_EQ(veg->total, 65);

    const auto mild = recommendWithinBudget(menu, 60, {false, true});
    ASSERT_TRUE(mild);
    EXPECT_EQ(mild->orderCode(), "A1 B2");
    EXPECT_EQ(mild->total, 60);
}

TEST(BudgetTest, ReturnsNothingWhenNoDishFits) {
    const Menu menu = lunchMenu();
    EXPECT_FALSE(recommendWithinBudget(menu, 10));
    EXPECT_FALSE(recommendWithinBudget(Menu(), 500));
}

TEST(BudgetTest, RejectsBudgetsOutOfRange) {
    const Menu menu = lunchMenu();
    EXPECT_THROW(recommendWithinBudget(menu, -1), std::invalid_argument);
    EXPECT_THROW(recommendWithinBudget(menu, kMaxBudget + 1), std::invalid_argument);
}

}  // namespace
