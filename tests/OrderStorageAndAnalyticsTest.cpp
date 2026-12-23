#include "DeliveryApp.h"
#include "Kiosk.h"
#include "Menu/GetMenuData.h"
#include "Order/OrderStorage.h"
#include "Order/SalesAnalytics.h"
#include "Util/Csv.h"
#include "Util/TextWidth.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <random>
#include <regex>
#include <sstream>
#include <string>
#include <system_error>

namespace {

constexpr char kChineseDish[] = "\xE6\xBB\xB7" "\xE8\x82\x89" "\xE9\xA3\xAF";
constexpr char kChineseShop[] = "\xE5\x8F\xB0\xE5\xA4\xA7\xE5\xB0\x8F\xE5\x90\x83\xE5\xBA\x97";

class TempStorageDir {
public:
    TempStorageDir() : dir_(createDir()) {}
    TempStorageDir(const TempStorageDir&) = delete;
    TempStorageDir& operator=(const TempStorageDir&) = delete;

    ~TempStorageDir() {
        std::error_code ignored;
        std::filesystem::remove_all(dir_, ignored);
    }

    std::string file(const std::string& name) const { return (dir_ / name).string(); }

private:
    static std::filesystem::path createDir() {
        const auto base = std::filesystem::temp_directory_path();
        std::random_device rd;
        for (int i = 0; i < 16; ++i) {
            const auto candidate = base / ("foodpanda-chan-storage-test-" + std::to_string(rd()));
            if (std::filesystem::create_directory(candidate)) return candidate;
        }
        throw std::runtime_error("Cannot create temporary storage directory");
    }

    std::filesystem::path dir_;
};

std::string stripCsi(const std::string& value) {
    const std::regex csi("\x1B\\[[0-?]*[ -/]*[@-~]");
    return std::regex_replace(value, csi, "");
}

void expectExact80Columns(const std::string& rendered) {
    std::istringstream rows(stripCsi(rendered));
    for (std::string row; std::getline(rows, row);) {
        SCOPED_TRACE(row);
        const int width = text::displayWidth(row);
        EXPECT_LE(width, ui::kWidth);
        if (row.compare(0, 2, "\xE2\x94") == 0) {
            EXPECT_EQ(width, ui::kWidth);
        }
    }
}

Menu makeSampleMenu(bool b1SoldOut = false) {
    return Menu({
        MenuItem{"A1", "Mains", "Braised pork rice", 45, false, {"hot"}},
        MenuItem{"A2", "Mains", kChineseDish, 55, false, {}},
        MenuItem{"B1", "Soups", "Fish ball soup", 35, b1SoldOut, {}},
    });
}

TEST(CsvWriteTest, EscapesQuotesCommasAndUtf8Losslessly) {
    const std::vector<std::string> fields = {
        "1", "107A01", "2026-12-20 14:20:00", "107", kChineseShop,
        "20", "46", "A1", "Rice, \"extra\" large", "45", "2", "no cilantro, extra soup", "90"
    };
    const std::string line = csv::joinLine(fields);
    EXPECT_EQ(csv::splitLine(line), fields);
}

TEST(OrderStorageTest, PersistsHistoryAcrossRestartsAndContinuesOrderCodes) {
    TempStorageDir tmp;
    const std::string ordersCsv = tmp.file("orders.csv");
    const std::string draftCsv = tmp.file("draft.csv");
    const std::vector<Restaurant> restaurants = {{107, "Braised Pork House", 20, 46}};

    {
        DeliveryApp app(restaurants, 5, false);
        app.configureStorage(ordersCsv, draftCsv);
        Kiosk kiosk(app, [](int) { return makeSampleMenu(); });
        ASSERT_TRUE(kiosk.handle("open 107"));
        ASSERT_TRUE(kiosk.handle("A1x2 B1 #no cilantro, extra sauce"));
        ASSERT_TRUE(kiosk.handle("pay"));
        ASSERT_TRUE(kiosk.handle("n"));  // skip the rose add-on
        ASSERT_EQ(app.history().size(), 1u);
        EXPECT_EQ(app.history().newest().code, "107A01");
    }

    {
        DeliveryApp app(restaurants, 5, false);
        app.configureStorage(ordersCsv, draftCsv);
        ASSERT_EQ(app.history().size(), 1u);
        EXPECT_EQ(app.history().newest().code, "107A01");
        EXPECT_EQ(app.history().newest().total, 145);  // 2*45 + 35 + 20 delivery
        EXPECT_EQ(app.history().newest().lines[1].note, "no cilantro, extra sauce");

        Kiosk kiosk(app, [](int) { return makeSampleMenu(); });
        ASSERT_TRUE(kiosk.handle("open 107"));
        ASSERT_TRUE(kiosk.handle("A2 #less salt"));
        ASSERT_TRUE(kiosk.handle("pay"));
        ASSERT_TRUE(kiosk.handle("n"));  // skip the rose add-on
        ASSERT_EQ(app.history().size(), 2u);
        EXPECT_EQ(app.history().newest().code, "107A02");
    }
}

TEST(OrderStorageTest, KeepsCategoriesRoseAndNoteAcrossRestarts) {
    TempStorageDir tmp;
    const std::string ordersCsv = tmp.file("orders.csv");
    const std::string draftCsv = tmp.file("draft.csv");
    const std::vector<Restaurant> restaurants = {{107, "Braised Pork House", 20, 46}};
    const auto grandTotal = [](DeliveryApp& app, Kiosk& kiosk) {
        kiosk.handle("history");
        kiosk.handle("grand total");
        EXPECT_EQ(app.page(), DeliveryApp::Page::GrandTotal);
        std::ostringstream out;
        app.render(out);
        return out.str();
    };

    std::string before;
    std::string note;
    {
        DeliveryApp app(restaurants, 5, false);
        app.configureStorage(ordersCsv, draftCsv);
        Kiosk kiosk(app, [](int) { return makeSampleMenu(); });
        ASSERT_TRUE(kiosk.handle("open 107"));
        ASSERT_TRUE(kiosk.handle("A1x2 B1"));
        ASSERT_TRUE(kiosk.handle("pay"));
        ASSERT_TRUE(kiosk.handle("y"));  // add the rose
        note = app.history().newest().note;
        ASSERT_TRUE(kiosk.handle(""));
        before = grandTotal(app, kiosk);
    }

    DeliveryApp app(restaurants, 5, false);
    app.configureStorage(ordersCsv, draftCsv);
    EXPECT_EQ(app.skippedJournalLines(), 0);
    ASSERT_EQ(app.history().size(), 1u);
    const OrderRecord& loaded = app.history().newest();
    EXPECT_EQ(loaded.lines[0].category, "Mains");
    EXPECT_EQ(loaded.lines[1].category, "Soups");
    EXPECT_EQ(loaded.roseFee, 50);
    EXPECT_EQ(loaded.total, 195);  // 2*45 + 35 + 20 delivery + 50 rose
    EXPECT_FALSE(note.empty());
    EXPECT_EQ(loaded.note, note);

    Kiosk kiosk(app, [](int) { return makeSampleMenu(); });
    const std::string after = grandTotal(app, kiosk);
    EXPECT_EQ(after.find("Uncategorized"), std::string::npos);
    // The same totals and shares as before the restart; only the message row may differ.
    EXPECT_EQ(after.substr(0, after.rfind("\xE2\x94\x98")), before.substr(0, before.rfind("\xE2\x94\x98")));
}

TEST(OrderStorageTest, LoadsJournalsWrittenBeforeTheCategoryColumns) {
    TempStorageDir tmp;
    const std::string ordersCsv = tmp.file("orders.csv");
    {
        std::ofstream out(ordersCsv, std::ios::binary);
        out << "order_number,order_code,timestamp,restaurant_id,restaurant_name,delivery_fee,"
               "restaurant_rating,item_code,item_name,unit_price,quantity,note,line_subtotal,"
               "coupon_code,discount\n";
        out << "1,107A01,2026-12-20 12:00:00,107,Shop A,20,45,A1,Rice,45,2,,90,SAVE,10\n";
    }
    // A new order goes under the old header.
    OrderRecord added{2, "107A02", {107, "Shop A", 20, 45}, {{"B1", "Soup", 35, 1, "", "Soups"}}, 105, 20};
    added.roseFee = 50;
    storage::appendOrder(ordersCsv, added);

    const OrderLoadResult loaded = storage::loadOrders(ordersCsv);
    EXPECT_EQ(loaded.skippedLines, 0);
    ASSERT_EQ(loaded.orders.size(), 2u);
    EXPECT_EQ(loaded.orders[0].total, 100);
    EXPECT_EQ(loaded.orders[0].lines[0].category, "");
    EXPECT_EQ(loaded.orders[1].total, 105);
    EXPECT_EQ(loaded.orders[1].lines[0].category, "Soups");
}

TEST(OrderStorageTest, DemoOrdersUseTheMenusCategories) {
    TempStorageDir tmp;
    const std::string ordersCsv = tmp.file("orders.csv");
    storage::seedDemoOrders(ordersCsv);
    for (const auto& order : storage::loadOrders(ordersCsv).orders) {
        const Menu menu = getMenuDataOrEmpty(menuPathFor(order.restaurant.id));
        for (const auto& line : order.lines) {
            SCOPED_TRACE(order.code + " " + line.code);
            const MenuItem* item = menu.find(line.code);
            ASSERT_NE(item, nullptr);
            EXPECT_EQ(line.category, item->category);
        }
    }
}

TEST(OrderStorageTest, SkipsCorruptedOrTruncatedLinesDuringRecovery) {
    TempStorageDir tmp;
    const std::string ordersCsv = tmp.file("orders.csv");
    {
        std::ofstream out(ordersCsv, std::ios::binary);
        out << "order_number,order_code,timestamp,restaurant_id,restaurant_name,delivery_fee,"
               "restaurant_rating,item_code,item_name,unit_price,quantity,note,line_subtotal\n";
        out << "1,107A01,2026-12-20 12:00:00,107,Shop A,20,45,A1,Rice,45,2,less oil,90\n";
        out << "2,107A02,2026-12-20 12:05:00,107,Shop A,20,45,\"unclosed quote\n";
        out << "3,107A03,2026-12-20 12:10:00,107,Shop A,20,45,A1,Rice,45,2,bad subtotal,999\n";
        out << "4,107A04,2026-12-20 12:15:00,107,Shop A,20,45,B1,Soup,35,1,,35\n";
    }

    const OrderLoadResult loaded = storage::loadOrders(ordersCsv);
    EXPECT_EQ(loaded.skippedLines, 2);
    ASSERT_EQ(loaded.orders.size(), 2u);
    EXPECT_EQ(loaded.orders[0].code, "107A01");
    EXPECT_EQ(loaded.orders[1].code, "107A04");
    EXPECT_EQ(storage::nextOrderNumber(loaded.orders), 5);
}

TEST(OrderStorageTest, ResumesUnfinishedDraftAfterQuitAndSkipsSoldOutItems) {
    TempStorageDir tmp;
    const std::string ordersCsv = tmp.file("orders.csv");
    const std::string draftCsv = tmp.file("draft.csv");
    const std::vector<Restaurant> restaurants = {{107, "Braised Pork House", 20, 46}};

    // Run 1: add items and quit without paying.
    {
        DeliveryApp app(restaurants, 5, false);
        app.configureStorage(ordersCsv, draftCsv);
        Kiosk kiosk(app, [](int) { return makeSampleMenu(false); });
        ASSERT_TRUE(kiosk.handle("open 107"));
        ASSERT_TRUE(kiosk.handle("A1x2 B1 #no green onion"));
        EXPECT_FALSE(kiosk.handle("q"));
    }

    ASSERT_TRUE(std::filesystem::exists(draftCsv));

    // Run 2: B1 is now sold out; customer resumes and checks out.
    {
        DeliveryApp app(restaurants, 5, false);
        app.configureStorage(ordersCsv, draftCsv);
        Kiosk kiosk(app, [](int) { return makeSampleMenu(true); });
        EXPECT_NE(kiosk.message().find("resume"), std::string::npos);

        ASSERT_TRUE(kiosk.handle("resume"));
        EXPECT_EQ(app.page(), DeliveryApp::Page::Menu);
        ASSERT_EQ(app.session().cart().lines().size(), 1u);
        EXPECT_EQ(app.session().cart().lines()[0].code, "A1");
        EXPECT_EQ(app.session().cart().lines()[0].quantity, 2);
        EXPECT_NE(kiosk.message().find("skipped"), std::string::npos);

        ASSERT_TRUE(kiosk.handle("pay"));
        ASSERT_TRUE(kiosk.handle("n"));  // skip the rose add-on
        EXPECT_EQ(app.page(), DeliveryApp::Page::Receipt);
        EXPECT_FALSE(std::filesystem::exists(draftCsv));
    }
}

TEST(OrderStorageTest, ReordersPastOrderByCodeFromPersistedHistory) {
    TempStorageDir tmp;
    const std::string ordersCsv = tmp.file("orders.csv");
    const std::string draftCsv = tmp.file("draft.csv");
    const std::vector<Restaurant> restaurants = {{107, "Braised Pork House", 20, 46}};

    {
        DeliveryApp app(restaurants, 5, false);
        app.configureStorage(ordersCsv, draftCsv);
        Kiosk kiosk(app, [](int) { return makeSampleMenu(); });
        ASSERT_TRUE(kiosk.handle("open 107"));
        ASSERT_TRUE(kiosk.handle("A1x2 #extra sauce"));
        ASSERT_TRUE(kiosk.handle("pay"));
        ASSERT_TRUE(kiosk.handle("n"));  // skip the rose add-on
    }

    {
        DeliveryApp app(restaurants, 5, false);
        app.configureStorage(ordersCsv, draftCsv);
        Kiosk kiosk(app, [](int) { return makeSampleMenu(); });
        ASSERT_TRUE(kiosk.handle("history"));
        EXPECT_EQ(app.page(), DeliveryApp::Page::History);

        ASSERT_TRUE(kiosk.handle("reorder 107A01"));
        EXPECT_EQ(app.page(), DeliveryApp::Page::Menu);
        ASSERT_EQ(app.session().cart().lines().size(), 1u);
        EXPECT_EQ(app.session().cart().lines()[0].note, "extra sauce");

        ASSERT_TRUE(kiosk.handle("B1"));
        ASSERT_TRUE(kiosk.handle("pay"));
        ASSERT_TRUE(kiosk.handle("n"));  // skip the rose add-on
        EXPECT_EQ(app.history().size(), 2u);
        EXPECT_EQ(app.history().newest().code, "107A02");
    }
}

TEST(SalesAnalyticsTest, ComputesRankingsFiltersAndExportsCsvReport) {
    TempStorageDir tmp;
    const std::string ordersCsv = tmp.file("orders.csv");
    const std::string draftCsv = tmp.file("draft.csv");
    const std::string reportCsv = tmp.file("sales_report.csv");
    const std::vector<Restaurant> restaurants = {
        {107, "Braised Pork House", 20, 46},
        {108, "Noodle Bar", 15, 44},
    };

    DeliveryApp app(restaurants, 5, true);
    app.configureStorage(ordersCsv, draftCsv, reportCsv);
    Kiosk kiosk(app, [](int id) {
        if (id == 107) return makeSampleMenu();
        return Menu({MenuItem{"N1", "Noodles", "Beef noodles", 120, false, {}}});
    });

    ASSERT_TRUE(kiosk.handle("open 107"));
    ASSERT_TRUE(kiosk.handle("A1x3 B1 #no cilantro"));
    ASSERT_TRUE(kiosk.handle("pay"));
    ASSERT_TRUE(kiosk.handle("n"));  // skip the rose add-on
    ASSERT_TRUE(kiosk.handle(""));
    ASSERT_TRUE(kiosk.handle("open 108"));
    ASSERT_TRUE(kiosk.handle("N1x2 #extra spicy"));
    ASSERT_TRUE(kiosk.handle("pay"));
    ASSERT_TRUE(kiosk.handle("n"));  // skip the rose add-on
    ASSERT_TRUE(kiosk.handle(""));

    const SalesSummary all = analytics::analyzeSales(app.history().all());
    EXPECT_EQ(all.totalOrders, 2);
    EXPECT_EQ(all.totalItemsSold, 6);
    EXPECT_EQ(all.totalRevenue, 445);  // (3*45 + 35 + 20) + (2*120 + 15) = 190 + 255
    ASSERT_EQ(all.topItems.size(), 3u);
    EXPECT_EQ(all.topItems[0].code, "A1");
    EXPECT_EQ(all.topItems[0].quantitySold, 3);
    ASSERT_EQ(all.topRestaurants.size(), 2u);
    EXPECT_EQ(all.topRestaurants[0].restaurantId, 108);
    EXPECT_EQ(all.topRestaurants[0].revenue, 255);

    ASSERT_TRUE(kiosk.handle("stats"));
    EXPECT_EQ(app.page(), DeliveryApp::Page::Stats);
    {
        std::ostringstream out;
        app.render(out);
        expectExact80Columns(out.str());
        EXPECT_NE(stripCsi(out.str()).find("Top Selling Dishes"), std::string::npos);
        EXPECT_NE(stripCsi(out.str()).find("$445"), std::string::npos);
    }

    ASSERT_TRUE(kiosk.handle("export"));
    EXPECT_TRUE(std::filesystem::exists(reportCsv));
    std::ifstream reportFile(reportCsv);
    std::string header, firstRow;
    ASSERT_TRUE(std::getline(reportFile, header));
    ASSERT_TRUE(std::getline(reportFile, firstRow));
    EXPECT_NE(header.find("quantity_sold"), std::string::npos);
    EXPECT_NE(firstRow.find("A1"), std::string::npos);
}

}  // namespace
