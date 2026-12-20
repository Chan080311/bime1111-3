#include "Menu/Menu.h"
#include "Menu/Deal.h"
#include "Order/Budget.h"

#include <gtest/gtest.h>

#include "TemporaryCsv.h"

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

// The deals of data/deals/107.csv: S1 is A1+B1+C2 ($80) for $70; S2 is A2+B2+C1 ($160) for $140.
std::vector<Deal> lunchDeals() {
    return {{"S1", "Pork rice set", {"A1", "B1", "C2"}, 70}, {"S2", "Chicken set", {"A2", "B2", "C1"}, 140}};
}

TEST(DealTest, DealsJoinTheMenuAsSetMealsWithTheirDishesTags) {
    const Menu menu = withDeals(lunchMenu(), lunchDeals());
    const MenuItem* pork = menu.find("s1");
    ASSERT_NE(pork, nullptr);
    EXPECT_EQ(pork->category, kSetMealCategory);
    EXPECT_EQ(pork->name, "Pork rice set (A1+B1+C2)");
    EXPECT_EQ(pork->price, 70);
    EXPECT_TRUE(pork->tags.empty());
    const MenuItem* chicken = menu.find("S2");
    ASSERT_NE(chicken, nullptr);
    EXPECT_EQ(chicken->tags, (std::vector<std::string>{"hot"}));
    EXPECT_EQ(dealValue(lunchDeals()[0], menu), 80);
}

TEST(DealTest, SkipsDealsWithUnknownDishesOrTakenCodes) {
    const Menu menu = withDeals(lunchMenu(), {{"S1", "Ghost set", {"A1", "Z9"}, 10},
                                              {"A1", "Clash set", {"A1", "B1"}, 10}});
    EXPECT_EQ(menu.items().size(), lunchMenu().items().size());
    EXPECT_EQ(menu.find("A1")->name, "Braised pork rice");
}

TEST(DealTest, ReadsDealFilesAndNamesTheBadLine) {
    TemporaryCsv csv;
    csv.write("code,name,items,price\ns1,Lunch set,a1+B1,50\n");
    const auto deals = getDealsOrEmpty(csv.path());
    ASSERT_EQ(deals.size(), 1u);
    EXPECT_EQ(deals[0].code, "S1");
    EXPECT_EQ(deals[0].items, (std::vector<std::string>{"A1", "B1"}));
    EXPECT_EQ(deals[0].price, 50);

    csv.write("code,name,items,price\nS1,Lunch set,A1,50\n");
    try {
        getDealsOrEmpty(csv.path());
        FAIL() << "a one-dish deal was accepted";
    } catch (const std::runtime_error& e) {
        EXPECT_NE(std::string(e.what()).find(":2: a deal needs at least 2 dishes"), std::string::npos);
    }
}

TEST(DealTest, MissingDealFileMeansNoDeals) {
    EXPECT_TRUE(getDealsOrEmpty("data/deals/no-such-restaurant.csv").empty());
    EXPECT_EQ(dealPathFor(107), "data/deals/107.csv");
}

TEST(BudgetTest, UsesADealWhenItGivesMoreFoodForTheMoney) {
    const Menu menu = withDeals(lunchMenu(), lunchDeals());
    // $70 buys S1, worth $80; without deals the best 3-category meal costs $80.
    const auto pick = recommendWithinBudget(menu, 70, {}, lunchDeals());
    ASSERT_TRUE(pick);
    EXPECT_EQ(pick->orderCode(), "S1");
    EXPECT_EQ(pick->total, 70);
    EXPECT_EQ(pick->value, 80);
    EXPECT_EQ(pick->saved(), 10);

    const auto withoutDeals = recommendWithinBudget(menu, 70);
    ASSERT_TRUE(withoutDeals);
    EXPECT_EQ(withoutDeals->saved(), 0);
    for (const MenuItem* item : withoutDeals->items) EXPECT_NE(item->category, kSetMealCategory);
}

TEST(BudgetTest, GivesEachPersonAFullMealWithinOneBudget) {
    const Menu menu = withDeals(lunchMenu(), lunchDeals());
    const auto pick = recommendWithinBudget(menu, 210, {}, lunchDeals(), 2);
    ASSERT_TRUE(pick);
    ASSERT_EQ(pick->meals.size(), 2u);
    EXPECT_EQ(pick->meals[0].size(), 1u);  // S1
    EXPECT_EQ(pick->meals[1].size(), 1u);  // S2
    EXPECT_EQ(pick->orderCode(), "S1 S2");
    EXPECT_EQ(pick->total, 210);
    EXPECT_EQ(pick->value, 240);
    EXPECT_EQ(pick->saved(), 30);
}

TEST(BudgetTest, SameDishForSeveralPeopleIsOrderedWithAQuantity) {
    const Menu menu = withDeals(lunchMenu(), lunchDeals());
    const auto pick = recommendWithinBudget(menu, 140, {}, lunchDeals(), 2);
    ASSERT_TRUE(pick);
    EXPECT_EQ(pick->orderCode(), "S1x2");
    EXPECT_EQ(pick->total, 140);
    EXPECT_EQ(pick->saved(), 20);
}

TEST(BudgetTest, FiltersApplyToDealsThroughTheirDishes) {
    const Menu menu = withDeals(lunchMenu(), lunchDeals());
    const auto mild = recommendWithinBudget(menu, 300, {false, true}, lunchDeals(), 2);
    ASSERT_TRUE(mild);
    for (const MenuItem* item : mild->items) EXPECT_NE(item->code, "S2");  // S2 has A2, tagged hot.
}

TEST(BudgetTest, NeedsADishForEveryPersonAndAValidGroupSize) {
    const Menu menu = lunchMenu();
    EXPECT_FALSE(recommendWithinBudget(menu, 20, {}, {}, 2));  // $15 egg for one, nothing left.
    EXPECT_TRUE(recommendWithinBudget(menu, 30, {}, {}, 2));   // Two braised eggs.
    EXPECT_THROW(recommendWithinBudget(menu, 100, {}, {}, 0), std::invalid_argument);
    EXPECT_THROW(recommendWithinBudget(menu, 100, {}, {}, kMaxPeople + 1), std::invalid_argument);
}

}  // namespace
