#include <gtest/gtest.h>
#include "Kiosk.h"
#include "Menu/GetMenuData.h"
#include "Menu/Deal.h"
#include "Order/Cart.h"
#include "TemporaryCsv.h"

TEST(InventoryTest, StockIsSharedAcrossNotesAndMealComponents) {
    const Menu menu = withDeals(Menu({
        {"A1", "Main", "Rice", 40, false, {}, 3},
        {"B1", "Drink", "Tea", 20, false, {}, 2}
    }), {{"S1", "Set", {"A1", "B1"}, 50}});
    Cart cart;
    cart.add(*menu.find("A1"), 2, "note one", &menu);
    EXPECT_THROW(cart.add(*menu.find("A1"), 2, "note two", &menu), std::invalid_argument);
    cart.add(*menu.find("S1"), 1, "", &menu);
    EXPECT_EQ(cart.remaining(*menu.find("A1"), menu), 0);
    EXPECT_EQ(cart.remaining(*menu.find("S1"), menu), 0);
    EXPECT_THROW(cart.add(*menu.find("S1"), 1, "", &menu), std::invalid_argument);
    ASSERT_TRUE(cart.undo());
    EXPECT_EQ(cart.remaining(*menu.find("A1"), menu), 1);
    cart.clear();
    EXPECT_EQ(cart.remaining(*menu.find("S1"), menu), 2);
}

TEST(InventoryTest, CheckoutPersistsStockAndAdminCanReplenishAndAddDishes) {
    const TemporaryCsv file;
    saveMenuData(file.path(), Menu({
        {"A1", "Main", "Rice", 40, false, {}, 3},
        {"B1", "Drink", "Tea", 20, false, {}, 2}
    }));
    DeliveryApp app({{101, "Cafe", 0, 45}});
    Kiosk kiosk(app, [&](int) { return getMenuData(file.path()); },
        [](int) { return std::vector<Deal>{{"S1", "Set", {"A1", "B1"}, 50}}; },
        [&](int, const Menu& menu) { saveMenuData(file.path(), menu); });
    kiosk.handle("101");
    kiosk.handle("S1x2");
    kiosk.handle("A1");
    kiosk.handle("A1");
    EXPECT_EQ(app.session().cart().itemCount(), 3);
    EXPECT_EQ(getMenuData(file.path()).find("A1")->stock, 3);
    kiosk.handle("pay");
    kiosk.handle("n");  // skip the rose add-on
    EXPECT_EQ(app.page(), DeliveryApp::Page::Receipt);
    EXPECT_EQ(getMenuData(file.path()).find("A1")->stock, 0);
    EXPECT_EQ(getMenuData(file.path()).find("B1")->stock, 0);
    kiosk.handle("");
    kiosk.handle("admin");
    kiosk.handle("1234");
    kiosk.handle("101");
    kiosk.handle("restock A1 5");
    kiosk.handle("additem C1 25 4 \"Dessert\" \"Rice cake\"");
    kiosk.handle("additem C1 25 4 \"Dessert\" \"Duplicate\"");
    const Menu result = getMenuData(file.path());
    EXPECT_EQ(result.find("A1")->stock, 5);
    ASSERT_NE(result.find("C1"), nullptr);
    EXPECT_EQ(result.find("C1")->name, "Rice cake");
    EXPECT_EQ(result.find("C1")->stock, 4);
    EXPECT_EQ(result.items().size(), 3u);
}

TEST(InventoryTest, CheckoutRejectsStockThatChangedAfterAdding) {
    Menu current({{"A1", "Main", "Rice", 40, false, {}, 3}});
    DeliveryApp app({{101, "Cafe", 0, 45}});
    Kiosk kiosk(app, [&](int) { return current; }, nullptr,
        [&](int, const Menu& menu) { current = menu; });
    kiosk.handle("101");
    kiosk.handle("A1x3");
    current = Menu({{"A1", "Main", "Rice", 40, false, {}, 2}});
    kiosk.handle("pay");
    kiosk.handle("n");  // skip the rose add-on
    EXPECT_EQ(app.page(), DeliveryApp::Page::Menu);
    EXPECT_EQ(app.session().cart().itemCount(), 3);
    EXPECT_EQ(current.find("A1")->stock, 2);
}
