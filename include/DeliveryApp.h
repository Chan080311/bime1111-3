#ifndef FOODPANDA_DELIVERYAPP_H
#define FOODPANDA_DELIVERYAPP_H

#include "Order/OrderHistory.h"
#include "Menu/Language.h"
#include "Panel/History/HistoryPanel.h"
#include "Panel/Menu/MenuPanel.h"
#include "Panel/Restaurant/RestaurantPanel.h"

#include <string>
#include <utility>
#include <vector>

/// Owns the kiosk's data and the root panels that render it.
class DeliveryApp {
public:
    static constexpr int kRosePrice = 50;
    enum class Page { Restaurants, Menu, Checkout, Receipt, Help, Qr, History, HistoryDetail, GrandTotal, Spin };

    DeliveryApp(const std::vector<Restaurant>& restaurants, int pageSize = 5, bool color = false);
    DeliveryApp(const DeliveryApp&) = delete;
    DeliveryApp& operator=(const DeliveryApp&) = delete;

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
    void render(std::ostream& out) const;

private:
    void renderPhoneMenu(std::ostream& out) const;

    RestaurantData data_;
    OrderSession session_;
    OrderHistory history_;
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
    Panel screen_;
    Panel menuScreen_;
    Panel checkoutScreen_;
    Panel receiptScreen_;
    Panel helpScreen_;
    Panel historyScreen_;
    Panel historyDetailScreen_;
    Panel grandTotalScreen_;
    Panel spinScreen_;
    RestaurantPanel* restaurantPanel_;
    MenuPanel* menuPanel_;
    HistoryPanel* historyPanel_;
    Page page_ = Page::Restaurants;
    Language language_ = Language::ZhTw;
};

#endif
