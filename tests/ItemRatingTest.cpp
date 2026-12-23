#include "DeliveryApp.h"
#include "Kiosk.h"
#include "Menu/Menu.h"
#include "Order/ItemRating.h"
#include "TemporaryCsv.h"
#include "Util/TextWidth.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <initializer_list>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

Menu testMenu(int) {
    return Menu({{"A1", "Rice", "Pork rice", 35, false, {}}, {"B1", "Soup", "Ball soup", 30, false, {}}});
}

class ItemRatingTest : public ::testing::Test {
protected:
    void type(std::initializer_list<const char*> lines) {
        for (const char* line : lines) ASSERT_TRUE(kiosk.handle(line)) << line;
    }
    bool reminded() const { return app.message().find("Reminder: you rated Pork rice [SKIP 1*]") != std::string::npos; }

    DeliveryApp app{{{101, "A", 20, 42}}, 5};
    Kiosk kiosk{app, testMenu};
};

TEST_F(ItemRatingTest, SavesAndLoadsRatingsAndCreatesTheFolder) {
    TemporaryCsv temporary;
    const auto folder = std::filesystem::path(temporary.path()).parent_path() / "new";
    const std::string path = (folder / "ratings.csv").string();
    ItemRatingStore store;
    store.set({101, "a1", "Rice, large", 2, "say \"less salt\", please"});
    EXPECT_THROW(store.set({101, "B1", "Soup", 6, ""}), std::invalid_argument);
    store.saveCsv(path);

    ItemRatingStore loaded;
    loaded.loadCsv(path);
    ASSERT_TRUE(loaded.find(101, "A1"));
    EXPECT_EQ(loaded.find(101, "A1")->score, 2);
    EXPECT_EQ(loaded.find(101, "A1")->note, "say \"less salt\", please");
    EXPECT_FALSE(loaded.find(102, "A1"));
    std::filesystem::remove_all(folder);
}

TEST_F(ItemRatingTest, ReportsAFileThatCannotBeWritten) {
    TemporaryCsv file;
    file.write("not a folder\n");
    app.configureRatings(file.path() + "/ratings.csv");
    type({"101", "A1", "pay", "n", "rate", "5"});
    EXPECT_NE(app.message().find("Cannot write"), std::string::npos);
    EXPECT_EQ(app.page(), DeliveryApp::Page::Rate);
}

TEST_F(ItemRatingTest, LongNotesWrapInsideTheFrame) {
    const std::string words(150, 'x');
    std::string chinese;
    for (int i = 0; i < 60; ++i) chinese += "\xE9\xB9\xBD";
    type({"101"});
    ASSERT_TRUE(kiosk.handle("A1 #" + words));
    type({"pay", "n", "rate"});
    ASSERT_TRUE(kiosk.handle("1 #" + chinese));
    type({"101", "A1", "pay", "n", "rate"});
    std::ostringstream out;
    ASSERT_NO_THROW(app.render(out));
    EXPECT_NE(out.str().find("Previous rating: [SKIP 1*]"), std::string::npos);
    std::istringstream rows(out.str());
    for (std::string row; std::getline(rows, row);) EXPECT_LE(text::displayWidth(row), ui::kWidth) << row;
}

TEST_F(ItemRatingTest, EveryWayOfOrderingALowRatedDishReminds) {
    type({"101", "A1 B1", "pay", "n", "rate", "1 #too salty", "5"});
    EXPECT_EQ(app.page(), DeliveryApp::Page::Restaurants);
    type({"101", "B1"});
    EXPECT_FALSE(reminded());
    type({"A1"});
    EXPECT_TRUE(reminded());
    EXPECT_NE(app.message().find("(too salty)"), std::string::npos);
    type({"A1 Z9"});
    EXPECT_TRUE(reminded());
    EXPECT_NE(app.message().find("No item Z9."), std::string::npos);
    type({"reset cart", "again"});
    EXPECT_TRUE(reminded());
    type({"b", "b", "reorder 101A01"});
    EXPECT_TRUE(reminded());
}

TEST_F(ItemRatingTest, ADishThatWasNotAddedDoesNotRemind) {
    type({"101", "A1", "pay", "n", "rate", "1", "101", "A1x99", "A1x99"});
    EXPECT_NE(app.message().find("."), std::string::npos);
    EXPECT_FALSE(reminded()) << app.message();
}

}  // namespace
