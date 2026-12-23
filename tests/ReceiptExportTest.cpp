#include "DeliveryApp.h"
#include "Kiosk.h"
#include "Menu/Language.h"
#include "Menu/Menu.h"
#include "Order/ReceiptExport.h"
#include "TemporaryCsv.h"
#include "Util/Csv.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {

std::string readFile(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

Receipt testReceipt() {
    Receipt receipt;
    receipt.restaurant = "Cafe";
    receipt.code = "101A01";
    receipt.lines = {{"A1", "Rice", 35, 2, "no egg", ""}};
    receipt.deliveryFee = 20;
    receipt.couponCode = "PANDA50";
    receipt.discount = 10;
    receipt.roseFee = 50;
    receipt.total = 130;
    return receipt;
}

class ReceiptExportTest : public ::testing::Test {
protected:
    void TearDown() override { std::filesystem::remove_all(folder); }
    TemporaryCsv temporary;
    const std::string folder =
        (std::filesystem::path(temporary.path()).parent_path() / "receipts").string();
};

TEST_F(ReceiptExportTest, ListsEveryAmountThatMakesUpTheTotal) {
    const std::string path = exportReceiptToFile(testReceipt(), "2026-12-23 12:00:00", Language::En, folder);
    EXPECT_EQ(path, folder + "/receipt_101A01.txt");
    const std::string text = readFile(path);
    for (const char* line : {"Time: 2026-12-23 12:00:00\n", "Rice  x2  $70\n", "(Note: no egg)\n", "Subtotal: $70\n",
                             "Delivery Fee: $20\n", "Coupon discount (PANDA50): -$10\n", "Rose add-on: $50\n",
                             "Total: $130\n"}) {
        EXPECT_NE(text.find(line), std::string::npos) << line << text;
    }
}

TEST_F(ReceiptExportTest, EveryMenuLanguageHasACompleteLabelRow) {
    std::ifstream in("data/receipt_labels.csv");
    std::string header;
    ASSERT_TRUE(std::getline(in, header));
    const auto columns = csv::splitLine(header).size();
    EXPECT_EQ(columns, 14u);
    std::size_t row = 0;
    for (std::string line; std::getline(in, line); ++row) {
        ASSERT_LT(row, supportedLanguages().size());
        const auto fields = csv::splitLine(line);
        ASSERT_EQ(fields.size(), columns) << line;
        EXPECT_EQ(fields[0], supportedLanguages()[row].code);
        for (const auto& field : fields) EXPECT_FALSE(field.empty()) << line;
    }
    EXPECT_EQ(row, supportedLanguages().size());
}

TEST_F(ReceiptExportTest, SaveOnTheReceiptPageWritesTheFileOnlyWhenEnabled) {
    DeliveryApp app{{{101, "Cafe", 20, 42}}, 5};
    app.setLanguage(Language::En);
    Kiosk kiosk{app, [](int) { return Menu({{"A1", "Rice", "Rice", 35, false, {}}}); }};
    for (const char* line : {"101", "A1", "pay", "y", "save"}) ASSERT_TRUE(kiosk.handle(line));
    EXPECT_EQ(app.message(), "Receipts are not saved in this mode.");

    app.configureReceipts(folder);
    ASSERT_TRUE(kiosk.handle("save"));
    EXPECT_NE(app.message().find("Receipt saved to "), std::string::npos);
    EXPECT_EQ(app.page(), DeliveryApp::Page::Receipt);
    EXPECT_NE(readFile(folder + "/receipt_101A01.txt").find("Total: $105\n"), std::string::npos);

    app.configureReceipts(temporary.path() + "/receipts");
    temporary.write("not a folder\n");
    ASSERT_TRUE(kiosk.handle("save"));
    EXPECT_NE(app.message().find("Cannot write"), std::string::npos);
}

}  // namespace
