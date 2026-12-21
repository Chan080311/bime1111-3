#include <gtest/gtest.h>

#include "DeliveryApp.h"
#include "Kiosk.h"
#include "Menu/GetMenuData.h"
#include "Order/Coupon.h"
#include "Order/OrderStorage.h"
#include "Order/SalesAnalytics.h"
#include "Util/TextWidth.h"

#include <chrono>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

namespace {

std::filesystem::path makeTempDir(const std::string& tag) {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto dir = std::filesystem::temp_directory_path() /
                     ("foodpanda_ext_" + tag + "_" + std::to_string(stamp));
    std::filesystem::create_directories(dir);
    return dir;
}

std::vector<Restaurant> sampleRestaurants() {
    return {
        {101, "Morning Lane", 20, 42},
        {102, "Sushi Hut", 50, 48},
        {103, "Beef Noodle", 30, 45},
        {107, "Rice Kitchen", 25, 39},
        {108, "Curry House", 40, 43},
    };
}

Menu sampleMenuFor(int id) {
    if (id == 101) {
        return Menu({
            {"A1", "Breakfast", "Egg crepe", 45, false, {"veg"}},
            {"B1", "Drinks", "Soy milk", 30, false, {"veg"}},
        });
    }
    if (id == 107) {
        return Menu({
            {"A1", "Rice", "Braised pork rice", 35, false, {}},
            {"A2", "Rice", "Chicken leg rice", 95, false, {"hot"}},
            {"B1", "Soup", "Meatball soup", 30, false, {}},
        });
    }
    if (id == 108) {
        return Menu({
            {"A1", "Curry", "Chicken curry rice", 120, false, {"hot"}},
            {"A2", "Curry", "Pork cutlet curry", 150, false, {}},
            {"C1", "Drinks", "Black tea", 25, false, {}},
        });
    }
    return Menu{};
}

void assertFrameWidth80(const std::string& screen) {
    std::istringstream in(screen);
    std::string line;
    int framedRows = 0;
    while (std::getline(in, line)) {
        if (line.size() >= 2 &&
            static_cast<unsigned char>(line[0]) == 0xE2 &&
            static_cast<unsigned char>(line[1]) == 0x94) {
            EXPECT_EQ(text::displayWidth(line), ui::kWidth) << "Uneven row: " << line;
            ++framedRows;
        }
    }
    EXPECT_GT(framedRows, 0);
}

}  // namespace

TEST(AdminCouponHeatmapFavTest, MerchantAdminEditsPriceAndSoldOutToCsv) {
    const auto dir = makeTempDir("admin");
    const std::string menuPath = (dir / "101.csv").string();
    saveMenuData(menuPath, sampleMenuFor(101));

    DeliveryApp app(sampleRestaurants(), 5, false);
    Kiosk kiosk(
        app,
        [&](int id) { return id == 101 ? getMenuDataOrEmpty(menuPath) : sampleMenuFor(id); },
        nullptr,
        [&](int id, const Menu& menu) {
            if (id == 101) saveMenuData(menuPath, menu);
        });

    EXPECT_TRUE(kiosk.handle("admin"));
    EXPECT_EQ(app.page(), DeliveryApp::Page::Admin);
    EXPECT_FALSE(app.adminState().unlocked);

    // Wrong PIN stays locked.
    EXPECT_TRUE(kiosk.handle("9999"));
    EXPECT_FALSE(app.adminState().unlocked);

    // Correct PIN unlocks.
    EXPECT_TRUE(kiosk.handle("1234"));
    EXPECT_TRUE(app.adminState().unlocked);

    // Select restaurant 101 and edit price + soldOut.
    EXPECT_TRUE(kiosk.handle("open 101"));
    ASSERT_TRUE(app.adminState().restaurant.has_value());
    EXPECT_TRUE(kiosk.handle("price A1 60"));
    EXPECT_TRUE(kiosk.handle("soldout B1"));

    std::ostringstream rendered;
    app.render(rendered);
    assertFrameWidth80(rendered.str());
    EXPECT_NE(rendered.str().find("$60"), std::string::npos);
    EXPECT_NE(rendered.str().find("SOLD OUT"), std::string::npos);

    // Verify persisted to CSV on disk.
    const Menu reloaded = getMenuData(menuPath);
    const MenuItem* a1 = reloaded.find("A1");
    const MenuItem* b1 = reloaded.find("B1");
    ASSERT_NE(a1, nullptr);
    ASSERT_NE(b1, nullptr);
    EXPECT_EQ(a1->price, 60);
    EXPECT_FALSE(a1->soldOut);
    EXPECT_TRUE(b1->soldOut);

    // Lock returns to Restaurants.
    EXPECT_TRUE(kiosk.handle("lock"));
    EXPECT_EQ(app.page(), DeliveryApp::Page::Restaurants);
    EXPECT_FALSE(app.adminState().unlocked);

    std::filesystem::remove_all(dir);
}

TEST(AdminCouponHeatmapFavTest, OnlyAnUnlockedMerchantCanChangeFeesAndRatings) {
    DeliveryApp app(sampleRestaurants(), 5, false);
    Kiosk kiosk(app, sampleMenuFor);

    // A customer on the restaurant list cannot change another shop.
    EXPECT_TRUE(kiosk.handle("update 102 0 50"));
    EXPECT_EQ(app.data().findById(102)->deliveryFee, 50);
    EXPECT_EQ(app.data().findById(102)->rating, 48);
    EXPECT_NE(kiosk.message().find("admin"), std::string::npos);

    // The locked screen and the help page do not give the PIN away.
    EXPECT_TRUE(kiosk.handle("admin"));
    std::ostringstream locked;
    app.render(locked);
    EXPECT_EQ(locked.str().find("1234"), std::string::npos);

    EXPECT_TRUE(kiosk.handle("1234"));
    EXPECT_TRUE(kiosk.handle("update 102 30 45"));
    EXPECT_EQ(app.data().findById(102)->deliveryFee, 30);
    EXPECT_EQ(app.data().findById(102)->rating, 45);
    EXPECT_TRUE(kiosk.handle("update 102 30"));
    EXPECT_NE(kiosk.message().find("update ID FEE RATING"), std::string::npos);

    // Leaving admin locks it again, so the next person needs the PIN.
    EXPECT_TRUE(kiosk.handle("b"));
    EXPECT_EQ(app.page(), DeliveryApp::Page::Restaurants);
    EXPECT_FALSE(app.adminState().unlocked);
    EXPECT_TRUE(kiosk.handle("admin"));
    EXPECT_FALSE(app.adminState().unlocked);
    EXPECT_TRUE(kiosk.handle("b"));

    EXPECT_TRUE(kiosk.handle("help"));
    std::ostringstream help;
    app.render(help);
    EXPECT_EQ(help.str().find("1234"), std::string::npos);
}

TEST(AdminCouponHeatmapFavTest, CouponAppliesAtCheckoutAndPersistsToOrdersCsv) {
    const auto dir = makeTempDir("coupon");
    const std::string ordersPath = (dir / "orders.csv").string();
    const std::string draftPath = (dir / "draft_cart.csv").string();

    DeliveryApp app(sampleRestaurants(), 5, false);
    app.configureStorage(ordersPath, draftPath);
    app.setCoupons({
        {"PANDA50", CouponType::FixedAmount, 50, 250, "$50 off orders $250+"},
        {"SAVE10", CouponType::PercentOff, 10, 200, "10% off orders $200+"},
        {"FREESHIP", CouponType::FreeDelivery, 0, 150, "Free delivery on $150+"},
    });

    Kiosk kiosk(app, sampleMenuFor);
    EXPECT_TRUE(kiosk.handle("open 108"));
    EXPECT_TRUE(kiosk.handle("A1"));  // $120

    // Below minSubtotal for PANDA50 ($250).
    EXPECT_TRUE(kiosk.handle("coupon PANDA50"));
    EXPECT_FALSE(app.session().coupon().has_value());

    // Add more to reach $270, then apply PANDA50.
    EXPECT_TRUE(kiosk.handle("A2"));  // +$150 -> subtotal $270
    EXPECT_TRUE(kiosk.handle("coupon panda50"));
    ASSERT_TRUE(app.session().coupon().has_value());
    EXPECT_EQ(app.session().currentDiscount().totalSaved(), 50);

    // Checkout: $270 + $40 delivery - $50 discount = $260. The confirmation
    // page must show the same total that will be charged.
    EXPECT_TRUE(kiosk.handle("pay"));
    ASSERT_EQ(app.page(), DeliveryApp::Page::Checkout);
    std::ostringstream checkoutOut;
    app.render(checkoutOut);
    assertFrameWidth80(checkoutOut.str());
    EXPECT_NE(checkoutOut.str().find("Coupon (PANDA50)"), std::string::npos);
    EXPECT_NE(checkoutOut.str().find("-$50"), std::string::npos);
    const std::string checkoutText = checkoutOut.str();
    const auto rowOf = [&checkoutText](const std::string& label) {
        const auto start = checkoutText.find(label);
        return start == std::string::npos ? std::string()
                                          : checkoutText.substr(start, checkoutText.find('\n', start) - start);
    };
    EXPECT_NE(rowOf("Total without rose").find("$260"), std::string::npos);
    EXPECT_NE(rowOf("Total with rose").find("$310"), std::string::npos);
    EXPECT_TRUE(kiosk.handle("n"));  // skip the rose add-on
    EXPECT_EQ(app.page(), DeliveryApp::Page::Receipt);

    std::ostringstream receiptOut;
    app.render(receiptOut);
    assertFrameWidth80(receiptOut.str());
    EXPECT_NE(receiptOut.str().find("PANDA50"), std::string::npos);
    EXPECT_NE(receiptOut.str().find("-$50"), std::string::npos);
    EXPECT_NE(receiptOut.str().find("$260"), std::string::npos);

    // The order details and the spending summary include the discount too.
    EXPECT_TRUE(kiosk.handle(""));
    EXPECT_TRUE(kiosk.handle("history"));
    EXPECT_TRUE(kiosk.handle(app.history().newest().code));
    ASSERT_EQ(app.page(), DeliveryApp::Page::HistoryDetail);
    std::ostringstream detailOut;
    app.render(detailOut);
    EXPECT_NE(detailOut.str().find("Coupon (PANDA50)"), std::string::npos);
    EXPECT_NE(detailOut.str().find("-$50"), std::string::npos);

    EXPECT_TRUE(kiosk.handle(""));
    EXPECT_TRUE(kiosk.handle("grand total"));
    ASSERT_EQ(app.page(), DeliveryApp::Page::GrandTotal);
    std::ostringstream summaryOut;
    app.render(summaryOut);
    assertFrameWidth80(summaryOut.str());
    EXPECT_NE(summaryOut.str().find("Before coupons"), std::string::npos);
    EXPECT_NE(summaryOut.str().find("$310"), std::string::npos);
    EXPECT_NE(summaryOut.str().find("Saved with coupons"), std::string::npos);
    // $270 of dishes and $40 delivery are shares of the $310 before coupons.
    EXPECT_NE(summaryOut.str().find("$40  (12.9%)"), std::string::npos);

    // Reload from CSV and verify coupon & discount persisted.
    const OrderLoadResult loaded = storage::loadOrders(ordersPath);
    EXPECT_EQ(loaded.skippedLines, 0);
    ASSERT_EQ(loaded.orders.size(), 1u);
    EXPECT_EQ(loaded.orders[0].couponCode, "PANDA50");
    EXPECT_EQ(loaded.orders[0].discount, 50);
    EXPECT_EQ(loaded.orders[0].total, 260);

    std::filesystem::remove_all(dir);
}

TEST(AdminCouponHeatmapFavTest, DemoSeederPeakHoursAndStatsFrameWidth) {
    const auto dir = makeTempDir("demo");
    const std::string ordersPath = (dir / "orders.csv").string();
    const std::string draftPath = (dir / "draft_cart.csv").string();

    const int seeded = storage::seedDemoOrders(ordersPath);
    EXPECT_EQ(seeded, 10);

    DeliveryApp app(sampleRestaurants(), 5, false);
    app.configureStorage(ordersPath, draftPath);
    EXPECT_EQ(app.skippedJournalLines(), 0);
    EXPECT_EQ(app.history().size(), 10u);

    const SalesSummary summary = analytics::analyzeSales(app.history().all());
    EXPECT_TRUE(summary.hasTimestampData);
    EXPECT_EQ(summary.totalOrders, 10);
    EXPECT_GT(summary.couponOrders, 0);
    EXPECT_GT(summary.totalDiscount, 0);
    ASSERT_EQ(summary.timeBuckets.size(), 5u);
    EXPECT_EQ(summary.timeBuckets[0].orderCount, 2);  // Breakfast
    EXPECT_EQ(summary.timeBuckets[1].orderCount, 3);  // Lunch
    EXPECT_EQ(summary.timeBuckets[2].orderCount, 1);  // Afternoon
    EXPECT_EQ(summary.timeBuckets[3].orderCount, 3);  // Dinner
    EXPECT_EQ(summary.timeBuckets[4].orderCount, 1);  // LateNight

    Kiosk kiosk(app, sampleMenuFor);
    EXPECT_TRUE(kiosk.handle("stats"));
    EXPECT_EQ(app.page(), DeliveryApp::Page::Stats);
    std::ostringstream statsOut;
    app.render(statsOut);
    assertFrameWidth80(statsOut.str());
    EXPECT_NE(statsOut.str().find("Peak Hours"), std::string::npos);
    EXPECT_NE(statsOut.str().find("Lunch"), std::string::npos);

    std::filesystem::remove_all(dir);
}

TEST(AdminCouponHeatmapFavTest, LastAndFavoritesQuickReorder) {
    const auto dir = makeTempDir("fav");
    const std::string ordersPath = (dir / "orders.csv").string();
    const std::string draftPath = (dir / "draft_cart.csv").string();

    storage::seedDemoOrders(ordersPath);

    DeliveryApp app(sampleRestaurants(), 5, false);
    app.configureStorage(ordersPath, draftPath);
    Kiosk kiosk(app, sampleMenuFor);

    // Open favorites and check frame width.
    EXPECT_TRUE(kiosk.handle("fav"));
    EXPECT_EQ(app.page(), DeliveryApp::Page::Favorites);
    std::ostringstream favOut;
    app.render(favOut);
    assertFrameWidth80(favOut.str());
    EXPECT_NE(favOut.str().find("Braised pork rice"), std::string::npos);

    // Type "1" to quick-order the #1 favorite dish (107 A1 Braised pork rice).
    EXPECT_TRUE(kiosk.handle("1"));
    EXPECT_EQ(app.page(), DeliveryApp::Page::Menu);
    EXPECT_EQ(app.session().restaurant().id, 107);
    ASSERT_EQ(app.session().cart().lines().size(), 1u);
    EXPECT_EQ(app.session().cart().lines()[0].code, "A1");

    // Go back (b twice: the cart is not empty) and test `last` (reorders
    // latest order #10 at restaurant 107).
    EXPECT_TRUE(kiosk.handle("b"));
    EXPECT_TRUE(kiosk.handle("b"));
    EXPECT_TRUE(kiosk.handle("last"));
    EXPECT_EQ(app.page(), DeliveryApp::Page::Menu);
    EXPECT_EQ(app.session().restaurant().id, 107);
    EXPECT_GE(app.session().cart().itemCount(), 2);

    std::filesystem::remove_all(dir);
}
