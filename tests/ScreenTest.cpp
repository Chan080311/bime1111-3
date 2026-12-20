#include "DeliveryApp.h"
#include "GetRestaurantData.h"
#include "Kiosk.h"
#include "Menu/GetMenuData.h"
#include "Panel/Panel.h"
#include "Qr/MenuQrText.h"
#include "Qr/QrCode.h"
#include "Util/TextWidth.h"

#include <gtest/gtest.h>

#include <memory>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

constexpr char kVertical[] = "\xE2\x94\x82";
constexpr char kChinese[] = "\xE6\xBB\xB7" "\xE8\x82\x89" "\xE9\xA3\xAF";

class Literal : public Renderable {
public:
    explicit Literal(char value) : value_(value) {}
    void render(std::ostream& out) const override { out << value_; }
private:
    char value_;
};

std::string render(const DeliveryApp& app) {
    std::ostringstream out;
    app.render(out);
    return out.str();
}

std::string withoutCsi(const std::string& value) {
    const std::regex csi("\x1B\\[[0-?]*[ -/]*[@-~]");
    return std::regex_replace(value, csi, "");
}

void expectWidths(const std::string& screen) {
    std::istringstream rows(withoutCsi(screen));
    for (std::string row; std::getline(rows, row);) {
        SCOPED_TRACE(row);
        const auto width = text::displayWidth(row);
        EXPECT_LE(width, ui::kWidth);
        if (row.compare(0, 2, "\xE2\x94") == 0) {
            EXPECT_EQ(width, ui::kWidth);
        }
    }
}

TEST(ScreenTest, PanelRendersChildrenInOrderAndCountsOnlyDirectChildren) {
    Panel panel;
    std::ostringstream out;
    panel.render(out);
    EXPECT_TRUE(out.str().empty());
    EXPECT_EQ(panel.childCount(), 0u);
    panel.addComponent(std::make_unique<Literal>('a'));

    auto nested = std::make_unique<Panel>();
    nested->addComponent(std::make_unique<Literal>('b'));
    nested->addComponent(std::make_unique<Literal>('c'));
    EXPECT_EQ(nested->childCount(), 2u);
    panel.addComponent(std::move(nested));
    panel.addComponent(std::make_unique<Literal>('d'));

    EXPECT_EQ(panel.childCount(), 3u);
    EXPECT_THROW(panel.addComponent(nullptr), std::invalid_argument);
    EXPECT_EQ(panel.childCount(), 3u);
    panel.render(out);
    EXPECT_EQ(out.str(), "abcd");
}

TEST(ScreenTest, RestaurantPageReadsLiveFiltersAndOmitsTheOwnerCommand) {
    DeliveryApp app({{101, "Cafe", 20, 42}, {102, "Noodles", 0, 45}}, 2);
    EXPECT_EQ(app.screen().childCount(), 1u);
    const auto initial = render(app);
    EXPECT_NE(initial.find("FoodPanda  /  Restaurants"), std::string::npos);
    EXPECT_NE(initial.find("Filters: none"), std::string::npos);
    EXPECT_NE(initial.find("Free"), std::string::npos);
    EXPECT_NE(initial.find("\xE2\x98\x85 4.5"), std::string::npos);
    EXPECT_EQ(initial.find("update"), std::string::npos);
    EXPECT_EQ(initial.find('\x1B'), std::string::npos);

    app.data().setMaxDeliveryFee(30);
    app.data().setMinRating(40);
    app.data().setSortMode(SortMode::DeliveryFeeAscending);
    const auto sorted = render(app);
    EXPECT_NE(sorted.find("Max fee $30 \xC2\xB7 Rating \xE2\x89\xA5 4.0 \xC2\xB7 Sorted by fee"),
              std::string::npos);
    EXPECT_LT(sorted.find("Noodles"), sorted.find("Cafe"));
    app.data().setSortMode(SortMode::RatingDescending);
    EXPECT_NE(render(app).find("Sorted by rating"), std::string::npos);
    app.data().setMinRating(50);
    const auto empty = render(app);
    EXPECT_NE(empty.find("No matching restaurants."), std::string::npos);
    EXPECT_NE(empty.find("Page 1 / 1"), std::string::npos);
}

TEST(ScreenTest, ColoredScreensKeepExactWidthsWithChineseText) {
    std::string longName;
    for (int i = 0; i < 25; ++i) longName += kChinese;
    const Restaurant restaurant{107, longName, 20, 45};
    const MenuItem rice{"A1", kChinese, kChinese, 35, false, {"hot"}};
    const MenuItem soup{"B1", kChinese, "Soup", 25, true, {"veg"}};
    DeliveryApp app({restaurant}, 5, true);
    app.setMessage("Added " + longName, ui::Style::Success);

    const auto restaurants = render(app);
    EXPECT_NE(restaurants.find("\x1B[1;97;48;5;198m"), std::string::npos);
    EXPECT_NE(restaurants.find("\x1B[32m"), std::string::npos);
    expectWidths(restaurants);

    app.session().open(restaurant, Menu({rice, soup}));
    app.session().cart().add(rice, 2, longName);
    app.showPage(DeliveryApp::Page::Menu);
    app.setMessage("This dish is sold out.", ui::Style::Error);
    const auto menu = render(app);
    EXPECT_NE(menu.find("0 sold out"), std::string::npos);
    EXPECT_NE(menu.find("\x1B[33m [hot]"), std::string::npos);
    EXPECT_NE(menu.find("\x1B[31m"), std::string::npos);
    expectWidths(menu);

    std::istringstream rows(withoutCsi(menu));
    bool sawSideBySide = false;
    for (std::string row; std::getline(rows, row);) {
        if (row.find("A1") == std::string::npos || row.find("Note:") != std::string::npos) continue;
        const auto divider = row.find(kVertical, sizeof(kVertical) - 1);
        if (divider == std::string::npos) continue;
        EXPECT_EQ(text::displayWidth(row.substr(0, divider)), kMenuCellWidth + 1);
        sawSideBySide = row.find("2 \xC3\x97", divider) != std::string::npos;
    }
    EXPECT_TRUE(sawSideBySide);

    app.checkout();
    expectWidths(render(app));
    app.showPage(DeliveryApp::Page::History);
    expectWidths(render(app));
    ASSERT_TRUE(app.openHistoryOrder("107A01"));
    app.showPage(DeliveryApp::Page::HistoryDetail);
    expectWidths(render(app));
    app.showPage(DeliveryApp::Page::Help);
    expectWidths(render(app));
}

TEST(ScreenTest, PhoneMenuCentersTheFullRestaurant107QrInBothColorModes) {
    for (const bool color : {false, true}) {
        SCOPED_TRACE(color);
        DeliveryApp app(getRestaurantData(), 5, color);
        Kiosk kiosk(app, [](int id) { return getMenuDataOrEmpty(menuPathFor(id)); });
        ASSERT_TRUE(kiosk.handle("open 107"));
        ASSERT_TRUE(kiosk.handle("qr"));
        ASSERT_EQ(app.page(), DeliveryApp::Page::Qr);

        const auto screen = render(app);
        expectWidths(screen);
        if (!color) {
            EXPECT_EQ(screen.find('\x1B'), std::string::npos);
        }
        const auto& session = app.session();
        const auto& name = session.restaurant().name;
        EXPECT_NE(withoutCsi(screen).find("FoodPanda  /  Phone menu" + std::string(ui::kDot) + name),
                  std::string::npos);
        const auto code = encodeQr(menuQrText(name, session.menu()), QrErrorCorrection::Low);
        const std::string indent((ui::kWidth - code.size - 8) / 2, ' ');
        std::string expected = "\n";
        for (const auto& line : renderQr(code, color)) expected += indent + line + '\n';
        EXPECT_NE(screen.find(expected), std::string::npos);
        EXPECT_NE(screen.find("Scan with your phone camera to read the menu."), std::string::npos);
        EXPECT_NE(screen.find("Press Enter or type b to go back to the menu."), std::string::npos);
    }
}

}  // namespace
