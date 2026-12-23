#include "DeliveryApp.h"
#include "Kiosk.h"
#include "Order/SplitBill.h"
#include "Panel/Component/Terminal.h"
#include "Util/TextWidth.h"

#include <gtest/gtest.h>

#include <sstream>
#include <string>

namespace {

TEST(SplitBillTest, SharesAlwaysAddUpToTheTotal) {
    for (int total : {0, 1, 19, 100, 145, 9999}) {
        for (int people = 1; people <= kMaxSplitPeople; ++people) {
            const SplitBill bill = splitBill(total, people);
            EXPECT_EQ(bill.share * people + bill.payingMore, total);
            EXPECT_GE(bill.payingMore, 0);
            EXPECT_LT(bill.payingMore, people);
        }
    }
}

class SplitReceiptTest : public ::testing::Test {
protected:
    // Rice $35 + delivery $20 + rose $50 = $105.
    void SetUp() override {
        for (const char* line : {"101", "A1", "pay", "y"}) ASSERT_TRUE(kiosk.handle(line));
        ASSERT_EQ(app.page(), DeliveryApp::Page::Receipt);
    }
    std::string screen() const {
        std::ostringstream out;
        app.render(out);
        return out.str();
    }
    // The amount at the end of the row that contains @p label, like "$27".
    std::string amount(const std::string& label) const {
        std::istringstream rows(screen());
        for (std::string row; std::getline(rows, row);) {
            if (row.find(label) == std::string::npos) continue;
            const std::size_t start = row.rfind('$');
            return row.substr(start, row.find(' ', start) - start);
        }
        return "";
    }
    DeliveryApp app{{{101, "Cafe", 20, 42}}, 5};
    Kiosk kiosk{app, [](int) { return Menu({{"A1", "Rice", "Rice", 35, false, {}}}); }};
};

TEST_F(SplitReceiptTest, SplitsTheWholeTotalAndCanBeChangedOrUndone) {
    EXPECT_EQ(screen().find("ways:"), std::string::npos);

    kiosk.handle("split 3");
    EXPECT_EQ(amount("Split 3 ways: everyone pays"), "$35");

    kiosk.handle("SPLIT 4");
    EXPECT_EQ(amount("Split 4 ways: 1 person pays"), "$27");
    EXPECT_EQ(amount("Split 4 ways: 3 people pay each"), "$26");
    EXPECT_EQ(screen().find("Split 3 ways"), std::string::npos);

    kiosk.handle("split 1");
    EXPECT_EQ(screen().find("ways:"), std::string::npos);
    EXPECT_EQ(app.page(), DeliveryApp::Page::Receipt);
}

TEST_F(SplitReceiptTest, RejectsBadPeopleCountsAndKeepsTheLastSplit) {
    kiosk.handle("split 3");
    for (const char* line : {"split", "split 0", "split -2", "split 21", "split two", "split 3 4",
                             "split 99999999999"}) {
        ASSERT_TRUE(kiosk.handle(line));
        EXPECT_EQ(app.message(), "Enter how many people share the bill (1-20), like split 3.") << line;
        EXPECT_EQ(amount("Split 3 ways: everyone pays"), "$35") << line;
    }
}

TEST_F(SplitReceiptTest, FitsTheScreenAndTheNextOrderStartsUnsplit) {
    kiosk.handle("split 20");
    std::istringstream rows(screen());
    for (std::string row; std::getline(rows, row);) EXPECT_LE(text::displayWidth(row), ui::kWidth) << row;

    for (const char* line : {"", "101", "A1", "pay", "n"}) ASSERT_TRUE(kiosk.handle(line));
    ASSERT_EQ(app.page(), DeliveryApp::Page::Receipt);
    EXPECT_EQ(screen().find("ways:"), std::string::npos);
}

}  // namespace
