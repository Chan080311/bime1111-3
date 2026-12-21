#include "Menu/GetMenuData.h"
#include "Menu/Menu.h"
#include "TemporaryCsv.h"
#include "Util/Csv.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

TEST(CsvTest, SplitsQuotedFieldsAndRemovesCarriageReturn) {
    EXPECT_EQ(csv::splitLine("A1,\"Rice, large\",\"Say \"\"hi\"\"\",\r"),
              (std::vector<std::string>{"A1", "Rice, large", "Say \"hi\"", ""}));
}

TEST(CsvTest, RejectsAnUnclosedQuote) {
    EXPECT_THROW(csv::splitLine("A1,\"Rice, large"), std::runtime_error);
}

TEST(CsvTest, ParsesOnlyWholeIntegersAndNamesTheFieldOnError) {
    EXPECT_EQ(csv::parseInt("42", "price"), 42);
    EXPECT_EQ(csv::parseInt("-7", "price"), -7);
    EXPECT_EQ(csv::parseInt("0", "price"), 0);

    for (const char* field : {"4.5", "3abc", "", "999999999999999999999999999999999999"}) {
        SCOPED_TRACE(field);
        try {
            csv::parseInt(field, "price");
            ADD_FAILURE() << "Expected std::runtime_error";
        } catch (const std::runtime_error& error) {
            EXPECT_EQ(std::string(error.what()), std::string("price is not an integer: '") + field + "'");
        }
    }
}

TEST(MenuTest, RejectsCodesThatAreNotLettersFollowedByDigits) {
    const std::vector<MenuItem> items{{"1A", "Rice", "Rice", 35, false, {}}};
    EXPECT_THROW(Menu{items}, std::invalid_argument);
}

TEST(MenuTest, RejectsDuplicateCodesIgnoringCase) {
    const std::vector<MenuItem> items{{"a1", "Rice", "Rice", 35, false, {}},
                                      {"A1", "Soup", "Soup", 25, false, {}}};
    EXPECT_THROW(Menu{items}, std::invalid_argument);
}

TEST(MenuTest, RejectsEmptyNamesAndNegativePrices) {
    const std::vector<MenuItem> emptyName{{"A1", "Rice", "", 35, false, {}}};
    const std::vector<MenuItem> negativePrice{{"A1", "Rice", "Rice", -1, false, {}}};
    EXPECT_THROW(Menu{emptyName}, std::invalid_argument);
    EXPECT_THROW(Menu{negativePrice}, std::invalid_argument);
}

TEST(MenuTest, LooksUpCodesIgnoringCase) {
    const Menu menu({{"bB12", "Rice", "Rice", 35, false, {}}});
    const MenuItem* item = menu.find("bb12");
    ASSERT_NE(item, nullptr);
    EXPECT_EQ(item->code, "BB12");
    EXPECT_EQ(item->name, "Rice");
    EXPECT_EQ(menu.find("BB12"), item);
    EXPECT_EQ(menu.find("ZZ9"), nullptr);
}

TEST(MenuTest, ListsEachCategoryInFirstSeenOrder) {
    const Menu menu({{"B1", "Soup", "Soup", 25, false, {}},
                     {"A1", "Rice", "Rice", 35, false, {}},
                     {"B2", "Soup", "Miso", 30, false, {}},
                     {"C1", "Drink", "Tea", 20, false, {}}});
    EXPECT_EQ(menu.categories(), (std::vector<std::string>{"Soup", "Rice", "Drink"}));
}

TEST(GetMenuDataTest, ReadsSoldOutFlagsAndSemicolonSeparatedTags) {
    const TemporaryCsv file;
    file.write("code,category,name,price,soldOut,tags\r\n"
               "a1,Rice,\"Rice, large\",35,no,\r\n"
               "B2,Soup,Miso soup,25,yes,veg;light\r\n");

    const Menu menu = getMenuData(file.path());
    ASSERT_EQ(menu.items().size(), 2u);
    const MenuItem& rice = menu.items()[0];
    EXPECT_EQ(rice.code, "A1");
    EXPECT_EQ(rice.category, "Rice");
    EXPECT_EQ(rice.name, "Rice, large");
    EXPECT_EQ(rice.price, 35);
    EXPECT_FALSE(rice.soldOut);
    EXPECT_TRUE(rice.tags.empty());

    const MenuItem& soup = menu.items()[1];
    EXPECT_EQ(soup.code, "B2");
    EXPECT_TRUE(soup.soldOut);
    EXPECT_EQ(soup.tags, (std::vector<std::string>{"veg", "light"}));
}

// The kiosk saves stock and admin edits to a separate folder, so the shipped
// menu stays unchanged and the saved copy wins once it exists.
TEST(GetMenuDataTest, PrefersTheSavedMenuAndNeverWritesTheShippedOne) {
    const TemporaryCsv shippedFile;
    shippedFile.write("code,category,name,price,soldOut,tags,stock\n"
                      "A1,Rice,Rice,35,no,,30\n");
    const auto shippedDir = std::filesystem::path(shippedFile.path()).parent_path();
    std::filesystem::rename(shippedFile.path(), menuPathFor(101, shippedDir.string()));
    const std::string savedDir = (shippedDir / "saved").string();

    EXPECT_EQ(getLatestMenuData(101, savedDir, shippedDir.string()).find("A1")->stock, 30);
    EXPECT_TRUE(getLatestMenuData(102, savedDir, shippedDir.string()).empty());

    const Menu loaded = getLatestMenuData(101, savedDir, shippedDir.string());
    auto items = loaded.items();
    items[0].stock = 28;
    saveMenuData(menuPathFor(101, savedDir), Menu(items));

    EXPECT_EQ(getLatestMenuData(101, savedDir, shippedDir.string()).find("A1")->stock, 28);
    EXPECT_EQ(getMenuData(menuPathFor(101, shippedDir.string())).find("A1")->stock, 30);
    std::filesystem::remove_all(savedDir);
    std::filesystem::rename(menuPathFor(101, shippedDir.string()), shippedFile.path());
}

TEST(GetMenuDataTest, ReportsThePhysicalLineNumberOfAnInvalidField) {
    const TemporaryCsv file;
    file.write("code,category,name,price,soldOut,tags\n"
               "A1,Rice,Rice,35,no,\n"
               "\n"
               "B2,Soup,Miso soup,4.5,yes,veg\n");

    try {
        getMenuData(file.path());
        FAIL() << "Expected std::runtime_error";
    } catch (const std::runtime_error& error) {
        EXPECT_EQ(std::string(error.what()), file.path() + ":4: price is not an integer: '4.5'");
    }
}

TEST(GetMenuDataTest, ReportsTheLineNumberOfTheFirstInvalidMenuItem) {
    const TemporaryCsv file;
    const struct {
        const char* row;
        const char* error;
    } cases[] = {
        {"1A,Rice,Rice,35,no,", "Bad menu code: '1A'"},
        {"A1,Rice,,35,no,", "Empty name for menu code A1"},
        {"A1,Rice,Rice,-1,no,", "Negative price for menu code A1"},
    };
    for (const auto& test : cases) {
        SCOPED_TRACE(test.row);
        file.write(std::string("code,category,name,price,soldOut,tags\n") + test.row +
                   "\nB2,Soup,Miso soup,4.5,yes,veg\n");
        try {
            getMenuData(file.path());
            ADD_FAILURE() << "Expected std::runtime_error";
        } catch (const std::runtime_error& error) {
            EXPECT_EQ(std::string(error.what()), file.path() + ":2: " + test.error);
        }
    }
}

TEST(GetMenuDataTest, ReportsTheLineNumberOfTheSecondOccurrenceOfACode) {
    const TemporaryCsv file;
    file.write("code,category,name,price,soldOut,tags\n"
               "A1,Rice,Rice,35,no,\n"
               "\n"
               "a1,Soup,Miso soup,25,no,\n");
    try {
        getMenuData(file.path());
        FAIL() << "Expected std::runtime_error";
    } catch (const std::runtime_error& error) {
        EXPECT_EQ(std::string(error.what()), file.path() + ":4: Duplicate menu code A1");
    }
}

TEST(GetMenuDataTest, ReturnsAnEmptyMenuForAMissingFile) {
    const TemporaryCsv file;
    EXPECT_TRUE(getMenuDataOrEmpty(file.path()).empty());
}

}  // namespace
