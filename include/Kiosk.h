#ifndef FOODPANDA_KIOSK_H
#define FOODPANDA_KIOSK_H

#include "DeliveryApp.h"
#include "Menu/Deal.h"

#include <functional>
#include <map>
#include <istream>
#include <optional>
#include <ostream>
#include <string>
#include <vector>

/// Reads one line per command and updates the active screen.
class Kiosk {
public:
    /// Gives the menu of a restaurant ID and may throw std::runtime_error.
    using MenuLoader = std::function<Menu(int restaurantId)>;
    /// Gives the set-meal deals of a restaurant ID; may be empty.
    using DealLoader = std::function<std::vector<Deal>(int restaurantId)>;
    /// Persists an edited menu for a restaurant ID; may throw std::runtime_error.
    using MenuSaver = std::function<void(int restaurantId, const Menu& menu)>;

    /// Without @p loadDeals no restaurant has deals; without @p saveMenu admin edits stay in memory.
    Kiosk(DeliveryApp& app, MenuLoader loadMenu, DealLoader loadDeals = nullptr,
          MenuSaver saveMenu = nullptr);

    /// Returns false if the user quits.
    bool handle(const std::string& line);
    const std::string& message() const { return app_.message(); }

    /// Runs until the user quits or the input ends. Clearing uses ANSI.
    void run(std::istream& in, std::ostream& out, bool clearScreen = true);

private:
    void handleRestaurantCommand(const std::string& line);
    void handleShowCommand(const std::string& line);
    void handleMenuCommand(const std::string& line, const std::string& command, bool single);
    void handleHistoryCommand(const std::string& line);
    void handleStatsCommand(const std::string& line);
    void handleAdminCommand(const std::string& line);
    void handleFavoritesCommand(const std::string& line);
    void handleCouponCommand(const std::string& line);
    void listCoupons();
    void openHistory();
    void openStats(std::optional<int> restaurantId);
    void openAdmin();
    void openFavorites();
    void resumeSavedCart();
    void reorderByCode(const std::string& code);
    void reorderLatest();
    void openRestaurant(int id, bool preserveCart = false);
    void switchLanguage(const std::string& line);
    /// The menu of @p id from the loader, translated to the current language.
    Menu menuFor(int id) const;
    Menu baseMenuFor(int id) const;
    void storeMenu(int id, const Menu& menu);
    void checkout(bool addRose = false);
    std::map<int, Menu> editedMenus_;
    std::vector<Deal> dealsFor(int id) const;
    void addOrderLine(const std::string& line);
    /// A sentence for each of the @p codes the customer rated 1-2, or "" when there are none.
    std::string lowRatingReminder(const std::vector<std::string>& codes) const;
    void recommendCombo(const std::string& line);
    void refreshSpinChoices();
    void animateSpin(std::ostream& out, bool clearScreen);

    DeliveryApp& app_;
    MenuLoader loadMenu_;
    DealLoader loadDeals_;
    MenuSaver saveMenu_;
    DeliveryApp::Page beforeHelp_ = DeliveryApp::Page::Restaurants;
    DeliveryApp::Page beforeHistory_ = DeliveryApp::Page::Restaurants;
    DeliveryApp::Page beforeCheckout_ = DeliveryApp::Page::Menu;
    bool menuOpenedFromSpin_ = false;
    // Set by a b that would clear a non-empty cart; a second b right after confirms.
    bool leaveRequested_ = false;
    bool leaveConfirmed_ = false;
};

#endif
