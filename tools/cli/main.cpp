#include "DeliveryApp.h"
#include "GetRestaurantData.h"
#include "Kiosk.h"
#include "Menu/Deal.h"
#include "Menu/GetMenuData.h"
#include "Menu/Language.h"
#include "Order/OrderStorage.h"

#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

// Everything the kiosk writes while it runs (orders, the unfinished cart, the
// sales report, the figure collection, dish ratings, saved receipts, and menus
// with updated stock or admin edits) goes here, so the shipped files under data/ never change. Delete it,
// or start with --reset, to begin again from the shipped data.
const std::string kRuntimeDir = "data/runtime";
const std::string kSavedMenuDir = kRuntimeDir + "/menus";

}  // namespace

// Run from the project folder so data/restaurants.csv and data/menus/ are found.
int main(int argc, char* argv[]) {
    bool clearScreen = true;
    bool color = true;
    bool persist = true;
    bool seedDemo = false;
    bool reset = false;
    Language initialLang = Language::ZhTw;

    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--no-clear") {
            clearScreen = false;
        } else if (arg == "--no-color") {
            color = false;
        } else if (arg == "--no-persist") {
            persist = false;
        } else if (arg == "--demo-data") {
            seedDemo = true;
        } else if (arg == "--reset") {
            reset = true;
        } else if (arg == "--lang" && i + 1 < argc) {
            if (!parseLanguageCode(argv[++i], initialLang)) {
                std::cerr << "Invalid language code. Use: zh|en|ja|ko|de|es|th|vi|id\n";
                return 2;
            }
        } else {
            std::cerr << "Usage: main [--no-clear] [--no-color] [--no-persist] [--demo-data] [--reset] [--lang CODE]\n";
            return 2;
        }
    }
    const std::string ordersCsv = kRuntimeDir + "/orders.csv";
    try {
        if (reset) {
            std::filesystem::remove_all(kRuntimeDir);
        }
        if (seedDemo) {
            storage::seedDemoOrders(ordersCsv);
        }
        DeliveryApp app(getRestaurantData(), 5, color);
        app.setLanguage(initialLang);
        app.configureCoupons("data/coupons.csv");
        app.configureFigures("data/figures/series.csv", "data/figures/lines.csv",
                             persist ? kRuntimeDir + "/collection.csv" : "");
        if (persist || seedDemo) {
            app.configureStorage(ordersCsv, kRuntimeDir + "/draft_cart.csv",
                                 kRuntimeDir + "/sales_report.csv");
        }
        if (persist) {
            app.configureRatings(kRuntimeDir + "/item_ratings.csv");
            app.configureReceipts(kRuntimeDir + "/receipts");
        }
        Kiosk::MenuSaver saveMenu;
        if (persist) {
            saveMenu = [](int id, const Menu& menu) {
                saveMenuData(menuPathFor(id, kSavedMenuDir), menu);
            };
        }
        Kiosk kiosk(app,
                    [persist](int id) {
                        return persist ? getLatestMenuData(id, kSavedMenuDir)
                                       : getMenuDataOrEmpty(menuPathFor(id));
                    },
                    [](int id) { return getDealsOrEmpty(dealPathFor(id)); },
                    saveMenu);
        kiosk.run(std::cin, std::cout, clearScreen);
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
