#include "DeliveryApp.h"
#include "Kiosk.h"
#include "Menu/Menu.h"
#include "Order/Kitchen.h"

#include <gtest/gtest.h>

#include <sstream>
#include <string>
#include <vector>

namespace {

CartLine line(int quantity) {
    CartLine result;
    result.code = "A1";
    result.name = "Rice";
    result.unitPrice = 35;
    result.quantity = quantity;
    return result;
}

std::vector<CartLine> portions(int count) { return {line(count)}; }

class KitchenTest : public testing::Test {
protected:
    long long minute = 0;
    KitchenQueue kitchen{[this] { return minute; }};
};

TEST(KitchenPrepTest, TakesBaseMinutesPlusMinutesPerPortion) {
    EXPECT_EQ(prepMinutes(portions(1)), 7);
    EXPECT_EQ(prepMinutes({line(2), line(1)}), 11);
}

TEST_F(KitchenTest, FirstOrderOnlyWaitsForItsOwnFood) {
    const auto ticket = kitchen.enqueue(portions(2));
    EXPECT_EQ(ticket.ordersAhead, 0);
    EXPECT_EQ(ticket.waitMinutes, 9);
    EXPECT_EQ(kitchen.waiting(), 1);
}

TEST_F(KitchenTest, LaterOrdersWaitForTheOrdersAhead) {
    kitchen.enqueue(portions(2));                 // ready at minute 9
    const auto second = kitchen.enqueue(portions(1));  // starts at 9, ready at 16
    EXPECT_EQ(second.ordersAhead, 1);
    EXPECT_EQ(second.waitMinutes, 16);

    minute = 4;
    const auto third = kitchen.enqueue(portions(1));   // starts at 16, ready at 23
    EXPECT_EQ(third.ordersAhead, 2);
    EXPECT_EQ(third.waitMinutes, 19);
}

TEST_F(KitchenTest, FinishedOrdersLeaveTheQueue) {
    kitchen.enqueue(portions(2));  // ready at minute 9
    minute = 30;
    EXPECT_EQ(kitchen.waiting(), 0);
    const auto ticket = kitchen.enqueue(portions(1));
    EXPECT_EQ(ticket.ordersAhead, 0);
    EXPECT_EQ(ticket.waitMinutes, 7);
}

TEST(KitchenReceiptTest, ReceiptShowsPickUpNumberAndWait) {
    DeliveryApp app{{{101, "A", 20, 42}}, 5};
    Kiosk kiosk{app, [](int) { return Menu({{"A1", "Rice", "Rice", 35, false, {}}}); }};
    ASSERT_TRUE(kiosk.handle("101"));
    ASSERT_TRUE(kiosk.handle("A1x2"));
    ASSERT_TRUE(kiosk.handle("pay"));
    ASSERT_TRUE(kiosk.handle("n"));  // skip the rose add-on
    std::ostringstream first;
    app.render(first);
    EXPECT_NE(first.str().find("Pick-up number 101A01: ready in about 9 min (0 orders ahead)"),
              std::string::npos);

    ASSERT_TRUE(kiosk.handle(""));
    ASSERT_TRUE(kiosk.handle("101"));
    ASSERT_TRUE(kiosk.handle("A1"));
    ASSERT_TRUE(kiosk.handle("pay"));
    ASSERT_TRUE(kiosk.handle("n"));  // skip the rose add-on
    std::ostringstream second;
    app.render(second);
    EXPECT_NE(second.str().find("Pick-up number 101A02: ready in about 16 min (1 order ahead)"),
              std::string::npos);
}

}  // namespace
