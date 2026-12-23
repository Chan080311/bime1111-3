#include "DeliveryApp.h"
#include "Kiosk.h"
#include "Menu/Menu.h"
#include "Order/Figures.h"
#include "TemporaryCsv.h"

#include <gtest/gtest.h>

#include <deque>
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

// Chances: rice 50%, rider 30%, gold 10%; an empty box 10%.
FigureSeries testSeries() {
    FigureSeries series;
    series.figures = {{"rice", "Rice Panda", Rarity::Common, 50, "Eat well!"},
                      {"rider", "Rider Panda", Rarity::Rare, 30, "On my way!"},
                      {"gold", "Golden Panda", Rarity::Secret, 10, "Lucky day!"}};
    series.lines = {{"miss", "Empty box."}, {"new", "New friend!"}, {"duplicate", "Again!"},
                    {"pity", "Pity!"}, {"complete", "Complete set!"}};
    return series;
}

/// Gives the queued rolls in order and records each bound it was asked for.
struct FakeRandom {
    std::deque<int> rolls;
    std::deque<int> bounds;
    FigureCollection::Random function() {
        return [this](int bound) {
            bounds.push_back(bound);
            const int roll = rolls.front();
            rolls.pop_front();
            return roll;
        };
    }
};

TEST(FiguresTest, RollsWalkThroughTheChancesInOrder) {
    FakeRandom random;
    random.rolls = {0, 49, 50, 79, 80, 89, 90, 99};
    FigureCollection collection(testSeries(), random.function());
    EXPECT_EQ(collection.draw().figure->id, "rice");
    EXPECT_EQ(collection.draw().figure->id, "rice");
    EXPECT_EQ(collection.draw().figure->id, "rider");
    EXPECT_EQ(collection.draw().figure->id, "rider");
    EXPECT_EQ(collection.draw().figure->id, "gold");
    EXPECT_EQ(collection.draw().figure->id, "gold");
    EXPECT_EQ(collection.draw().figure, nullptr);
    EXPECT_EQ(collection.draw().figure, nullptr);
    EXPECT_EQ(random.bounds.front(), 100);
    EXPECT_EQ(testSeries().missChance(), 10);
}

TEST(FiguresTest, SaysTheLineForEachSituation) {
    FakeRandom random;
    random.rolls = {0, 0, 95, 50, 85};
    FigureCollection collection(testSeries(), random.function());
    auto first = collection.draw();
    EXPECT_TRUE(first.isNew);
    EXPECT_EQ(first.message, "Eat well! New friend!");
    auto again = collection.draw();
    EXPECT_FALSE(again.isNew);
    EXPECT_EQ(again.message, "Eat well! Again!");
    EXPECT_EQ(collection.draw().message, "Empty box.");
    collection.draw();  // rider
    auto last = collection.draw();
    EXPECT_TRUE(last.completed);
    EXPECT_EQ(last.message, "Lucky day! Complete set!");
    EXPECT_EQ(collection.owned(), 3);
    EXPECT_EQ(collection.count("rice"), 2);
}

TEST(FiguresTest, PityGivesARareAfterTenDrawsWithoutOne) {
    FakeRandom random;
    for (int i = 0; i < kPityAfter; ++i) random.rolls.push_back(0);  // Ten rice pandas.
    random.rolls.push_back(35);  // Pity roll among rider (30) and gold (10).
    FigureCollection collection(testSeries(), random.function());
    for (int i = 0; i < kPityAfter; ++i) {
        EXPECT_EQ(collection.drawsUntilPity(), kPityAfter + 1 - i);
        EXPECT_FALSE(collection.draw().pity);
    }
    EXPECT_EQ(collection.drawsUntilPity(), 1);
    const auto pity = collection.draw();
    EXPECT_TRUE(pity.pity);
    EXPECT_EQ(pity.figure->id, "gold");
    EXPECT_EQ(random.bounds.back(), 40);
    EXPECT_EQ(pity.message, "Pity! Lucky day! New friend!");
    EXPECT_EQ(collection.drawsUntilPity(), kPityAfter + 1);
}

TEST(FiguresTest, SavesAndLoadsTheCollectionAndPityCounter) {
    TemporaryCsv file;
    FakeRandom random;
    random.rolls = {0, 0, 95};
    FigureCollection collection(testSeries(), random.function());
    for (int i = 0; i < 3; ++i) collection.draw();
    collection.save(file.path());

    FigureCollection loaded(testSeries(), random.function());
    loaded.load(file.path());
    EXPECT_EQ(loaded.count("rice"), 2);
    EXPECT_EQ(loaded.owned(), 1);
    EXPECT_EQ(loaded.drawsUntilPity(), kPityAfter + 1 - 3);
}

// data/runtime/ does not exist on the first run or after --reset.
TEST(FiguresTest, SaveMakesAMissingFolder) {
    TemporaryCsv file;
    const auto folder = std::filesystem::path(file.path()).parent_path() / "runtime";
    const std::string path = (folder / "collection.csv").string();
    FakeRandom random;
    random.rolls = {0};
    FigureCollection collection(testSeries(), random.function());
    collection.draw();
    collection.save(path);

    FigureCollection loaded(testSeries(), random.function());
    loaded.load(path);
    EXPECT_EQ(loaded.count("rice"), 1);
    std::filesystem::remove_all(folder);
}

TEST(FiguresTest, LoadsTheSeriesAndRejectsChancesOverOneHundred) {
    TemporaryCsv series;
    TemporaryCsv lines;
    series.write("id,name,rarity,chance,line\nrice,Rice Panda,common,60,Hi\ngold,Gold,secret,5,Wow\n");
    lines.write("key,text\nmiss,Empty\n");
    const FigureSeries loaded = loadFigureSeries(series.path(), lines.path());
    ASSERT_EQ(loaded.figures.size(), 2u);
    EXPECT_EQ(loaded.figures[1].rarity, Rarity::Secret);
    EXPECT_EQ(loaded.missChance(), 35);
    EXPECT_EQ(loaded.line("miss"), "Empty");
    EXPECT_EQ(loaded.line("none"), "");

    series.write("id,name,rarity,chance,line\nrice,Rice,common,60,Hi\ntea,Tea,common,50,Yo\n");
    EXPECT_THROW(loadFigureSeries(series.path(), lines.path()), std::runtime_error);
    series.write("id,name,rarity,chance,line\nrice,Rice,legendary,10,Hi\n");
    EXPECT_THROW(loadFigureSeries(series.path(), lines.path()), std::runtime_error);
    EXPECT_FALSE(FigureCollection(loadFigureSeries("no/such/file.csv", "")).active());
}

TEST(FiguresTest, ReceiptShowsTheBlindBoxAndTheCollectionPageShowsChances) {
    DeliveryApp app{{{101, "A", 20, 42}}, 5};
    app.setFigures(FigureCollection(testSeries(), [](int) { return 60; }));  // Always the rider.
    Kiosk kiosk{app, [](int) { return Menu({{"A1", "Rice", "Rice", 35, false, {}}}); }};
    ASSERT_TRUE(kiosk.handle("101"));
    ASSERT_TRUE(kiosk.handle("A1"));
    ASSERT_TRUE(kiosk.handle("pay"));
    ASSERT_TRUE(kiosk.handle("n"));
    std::ostringstream receipt;
    app.render(receipt);
    EXPECT_NE(receipt.str().find("Blind box: Rider Panda  (Rare, 30%)  NEW!"), std::string::npos);
    EXPECT_NE(receipt.str().find("On my way! New friend!"), std::string::npos);

    ASSERT_TRUE(kiosk.handle("figures"));
    EXPECT_EQ(app.page(), DeliveryApp::Page::Figures);
    std::ostringstream page;
    app.render(page);
    EXPECT_NE(page.str().find("Collected 1 / 3"), std::string::npos);
    EXPECT_NE(page.str().find("Rider Panda"), std::string::npos);
    EXPECT_NE(page.str().find("???"), std::string::npos);
    EXPECT_NE(page.str().find("10%"), std::string::npos);  // The empty box chance.
    ASSERT_TRUE(kiosk.handle("b"));
    EXPECT_EQ(app.page(), DeliveryApp::Page::Restaurants);
}

}  // namespace
