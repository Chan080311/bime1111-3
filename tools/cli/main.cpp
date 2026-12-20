#include "DeliveryApp.h"
#include "GetRestaurantData.h"
#include "Kiosk.h"
#include "Menu/Deal.h"
#include "Menu/GetMenuData.h"
#include "Menu/Language.h"
#include "Order/OrderStorage.h"

#include <iostream>
#include <stdexcept>
#include <string>

// Run from the project folder so data/restaurants.csv and data/menus/ are found.
int main(int argc, char* argv[]) {
    bool clearScreen = true;
    bool color = true;
    bool persist = true;
    bool seedDemo = false;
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
        } else if (arg == "--lang" && i + 1 < argc) {
            if (!parseLanguageCode(argv[++i], initialLang)) {
                std::cerr << "Invalid language code. Use: zh|en|ja|ko|de|es|th|vi|id\n";
                return 2;
            }
        } else {
            std::cerr << "Usage: main [--no-clear] [--no-color] [--no-persist] [--demo-data] [--lang CODE]\n";
            return 2;
        }
    }
    try {
        if (seedDemo) {
            storage::seedDemoOrders("data/orders.csv");
        }
        DeliveryApp app(getRestaurantData(), 5, color);
        app.setLanguage(initialLang);
        app.configureCoupons("data/coupons.csv");
        if (persist || seedDemo) {
            app.configureStorage("data/orders.csv", "data/draft_cart.csv", "data/sales_report.csv");
        }
        Kiosk::MenuSaver saveMenu;
        if (persist) saveMenu = [](int id, const Menu& menu) { saveMenuData(menuPathFor(id), menu); };
        Kiosk kiosk(app,
                    [](int id) { return getMenuDataOrEmpty(menuPathFor(id)); },
                    [](int id) { return getDealsOrEmpty(dealPathFor(id)); },
                    saveMenu);
        kiosk.run(std::cin, std::cout, clearScreen);
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
