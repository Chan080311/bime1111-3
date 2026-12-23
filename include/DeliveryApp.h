#ifndef FOODPANDA_DELIVERYAPP_H
#define FOODPANDA_DELIVERYAPP_H

#include "Menu/Deal.h"
#include "Menu/Language.h"
#include "Order/Coupon.h"
#include "Order/ItemRating.h"
#include "Order/Kitchen.h"
#include "Order/OrderHistory.h"
#include "Order/OrderStorage.h"
#include "Panel/Admin/AdminPanel.h"
#include "Order/Figures.h"
#include "Panel/Favorites/FavoritesPanel.h"
#include "Panel/Figures/FiguresPanel.h"
#include "Panel/History/HistoryPanel.h"
#include "Panel/Menu/MenuPanel.h"
#include "Panel/Restaurant/RestaurantPanel.h"
#include "Panel/Stats/StatsPanel.h"

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

struct CartRestoreResult {
    int restoredLines = 0;
    std::vector<std::string> skippedReasons;
};

/// Owns the kiosk's data and the root panels that render it.
class DeliveryApp {
public:
    static constexpr int kRosePrice = 50;
    enum class Page {
        Restaurants,
        Menu,
        Checkout,
        Receipt,
        Help,
        Qr,
        History,
        HistoryDetail,
        GrandTotal,
        Spin,
        Stats,
        Admin,
        Favorites,
        Figures,
        Rate
    };

    DeliveryApp(const std::vector<Restaurant>& restaurants, int pageSize = 5, bool color = false);
    DeliveryApp(const DeliveryApp&) = delete;
    DeliveryApp& operator=(const DeliveryApp&) = delete;

    void configureStorage(std::string orderLogPath, std::string draftCartPath,
                          std::string salesReportPath = "data/runtime/sales_report.csv");
    void configureCoupons(const std::string& couponsPath);
    /// @brief Loads the figure series; a non-empty @p collectionPath also loads and saves the collection there.
    void configureFigures(const std::string& seriesPath, const std::string& linesPath,
                          std::string collectionPath = "");
    void setFigures(FigureCollection figures) { figures_ = std::move(figures); }
    /// @brief Gives each restaurant's set-meal deals, so receipts can show what they saved.
    void setDealLoader(std::function<std::vector<Deal>(int restaurantId)> loadDeals) {
        loadDeals_ = std::move(loadDeals);
    }
    const FigureCollection& figures() const { return figures_; }
    void configureRatings(std::string ratingsPath);
    /// @brief Sets the folder for saved receipts; empty (the default) turns saving off.
    void configureReceipts(std::string receiptsDir) { receiptsDir_ = std::move(receiptsDir); }
    /// @brief Saves the receipt on screen as a text file and returns its path.
    /// Throws std::runtime_error if saving is off or the file cannot be written.
    std::string saveReceipt() const;
    /// @brief Shows the receipt's total split between @p people; 1 removes the split.
    void splitReceipt(int people) { receipt_.splitPeople = people; }
    ItemRatingStore& ratings() { return ratings_; }
    const ItemRatingStore& ratings() const { return ratings_; }
    const std::string& ratingsPath() const { return ratingsPath_; }
    bool startRatingLatest();
    int rateRestaurantId() const { return rateRestaurantId_; }
    const CartLine* currentRateItem() const;
    std::size_t rateIndex() const { return rateIndex_; }
    std::size_t rateCount() const { return pendingRateItems_.size(); }
    bool advanceRate();
    void setCoupons(std::vector<Coupon> coupons) { coupons_ = std::move(coupons); }
    const std::vector<Coupon>& coupons() const { return coupons_; }

    const std::string& salesReportPath() const { return salesReportPath_; }
    void persistDraft();
    void discardDraft();
    bool hasSavedDraft() const { return savedDraft_.has_value(); }
    const std::optional<DraftCartSnapshot>& savedDraft() const { return savedDraft_; }
    int skippedJournalLines() const { return skippedJournalLines_; }
    CartRestoreResult restoreCartItems(const std::vector<CartLine>& items);

    AdminState& adminState() { return adminState_; }
    const AdminState& adminState() const { return adminState_; }
    const std::string& adminPin() const { return adminPin_; }
    void setAdminPin(std::string pin) { adminPin_ = std::move(pin); }

    RestaurantData& data() { return data_; }
    const RestaurantData& data() const { return data_; }
    RestaurantList& table() { return restaurantPanel_->table(); }
    const RestaurantList& table() const { return restaurantPanel_->table(); }
    OrderSession& session() { return session_; }
    const OrderSession& session() const { return session_; }
    MenuList& menuList() { return menuPanel_->list(); }
    const OrderHistory& history() const { return history_; }
    HistoryList& historyList() { return historyPanel_->list(); }
    const HistoryList& historyList() const { return historyPanel_->list(); }
    SalesStatsView& statsView() { return *statsView_; }
    const FavoritesView& favoritesView() const { return *favoritesView_; }
    const OrderRecord& selectedHistoryOrder() const { return selectedHistoryOrder_; }
    bool openHistoryOrder(std::string_view code);
    struct SpinChoice { Restaurant restaurant; MenuItem item; };
    void setSpinChoices(std::vector<SpinChoice> choices) { spinChoices_ = std::move(choices); spinResult_ = -1; }
    std::vector<SpinChoice>& spinChoices() { return spinChoices_; }
    const std::vector<SpinChoice>& spinChoices() const { return spinChoices_; }
    int spinResult() const { return spinResult_; }
    void setSpinResult(int result) { spinResult_ = result; }
    int spinBudget() const { return spinBudget_; }
    void setSpinBudget(int value) { spinBudget_ = value; spinResult_ = -1; }
    bool spinVeg() const { return spinVeg_; }
    void setSpinVeg(bool value) { spinVeg_ = value; spinResult_ = -1; }
    void setPageSize(int pageSize);
    int pageSize() const { return pageSize_; }

    void setMessage(std::string message, ui::Style style = ui::Style::Plain);
    const std::string& message() const { return feedback_.message; }
    bool colorEnabled() const { return color_; }
    void showPage(Page page) { page_ = page; }
    Page page() const { return page_; }
    Language language() const { return language_; }
    void setLanguage(Language lang) { language_ = lang; }
    const Panel& screen() const { return screen_; }
    void checkout(bool addRose = false);
    // Throws std::length_error if the menu cannot fit on the phone menu screen.
    void showPhoneMenu();
    // Exports the currently visible sales analytics summary to salesReportPath_.
    std::string exportSalesReport() const;
    void render(std::ostream& out) const;

private:
    void renderPhoneMenu(std::ostream& out) const;

    RestaurantData data_;
    OrderSession session_;
    OrderHistory history_;
    KitchenQueue kitchen_;
    OrderRecord selectedHistoryOrder_;
    Receipt receipt_;
    std::vector<std::string> qrLines_;
    std::vector<SpinChoice> spinChoices_;
    int spinResult_ = -1;
    int spinBudget_ = -1;
    bool spinVeg_ = false;
    Feedback feedback_;
    bool color_;
    int pageSize_;
    std::string orderLogPath_;
    std::string draftCartPath_;
    std::string salesReportPath_ = "data/runtime/sales_report.csv";
    std::string ratingsPath_;
    std::string receiptsDir_;
    ItemRatingStore ratings_;
    int rateRestaurantId_ = 0;
    std::string rateRestaurantName_;
    std::vector<CartLine> pendingRateItems_;
    std::size_t rateIndex_ = 0;
    std::optional<DraftCartSnapshot> savedDraft_;
    int skippedJournalLines_ = 0;
    std::vector<Coupon> coupons_;
    AdminState adminState_;
    std::string adminPin_ = "1234";
    Panel screen_;
    Panel menuScreen_;
    Panel checkoutScreen_;
    Panel receiptScreen_;
    Panel helpScreen_;
    Panel historyScreen_;
    Panel historyDetailScreen_;
    Panel grandTotalScreen_;
    Panel spinScreen_;
    Panel statsScreen_;
    Panel adminScreen_;
    Panel favoritesScreen_;
    Panel figuresScreen_;
    FigureCollection figures_;
    std::string figuresPath_;
    std::function<std::vector<Deal>(int restaurantId)> loadDeals_;
    Panel rateScreen_;
    RestaurantPanel* restaurantPanel_;
    MenuPanel* menuPanel_;
    HistoryPanel* historyPanel_;
    SalesStatsView* statsView_;
    FavoritesView* favoritesView_;
    Page page_ = Page::Restaurants;
    Language language_ = Language::ZhTw;
};

#endif
