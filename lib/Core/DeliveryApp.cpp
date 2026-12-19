#include "DeliveryApp.h"
#include "Panel/Component/Title.h"
#include "Qr/MenuQrText.h"
#include "Qr/QrCode.h"
#include "Util/TextWidth.h"

#include <memory>
#include <stdexcept>
#include <utility>
#include <random>
#include <sstream>

namespace {

class HelpView : public Renderable {
public:
    explicit HelpView(bool color) : color_(color) {}

    void render(std::ostream& out) const override {
        ui::rule(out, ui::Rule::Middle);
        heading(out, "Browse restaurants");
        ui::row(out, "ID / open ID       Open a menu by restaurant ID");
        ui::row(out, "n / p              Next / previous page");
        ui::row(out, "show 1..8          Set items shown per page");
        ui::row(out, "fee 30             Set the maximum delivery fee in dollars");
        ui::row(out, "rating 4.5         Set the minimum rating in stars (e.g. 45 also works)");
        ui::row(out, "sort id|fee|rating Change the sort order");
        ui::row(out, "clear              Clear the filters");
        ui::row(out, "history            View past orders");
        ui::rule(out, ui::Rule::Middle);
        heading(out, "Order from a menu");
        ui::row(out, "A1x2 B1 #no ice    Add items (x2 or *2 for quantity, # for a note)");
        ui::row(out, "again              Add your last order from this restaurant again");
        ui::row(out, "u / pay            Undo the last add / check out");
        ui::row(out, "y / n / b          Add rose (+$50) / skip / back at checkout");
        ui::row(out, "reset cart         Clear the cart (menu or spinner)");
        ui::row(out, "qr / b             Phone menu / back to the restaurants");
        ui::row(out, "n / p              Next / previous menu page");
        ui::row(out, "combo 150 veg      Suggest a set meal in budget (veg/mild optional)");
        ui::row(out, "lang en            Menu language: zh en ja ko de es th vi id");
        ui::rule(out, ui::Rule::Middle);
        heading(out, "Order history");
        ui::row(out, "101A01             View items of a past order by its order ID");
        ui::row(out, "n / p / b          Next / previous page / go back");
        ui::row(out, "grand total         View total spending and item breakdown");
        ui::rule(out, ui::Rule::Middle);
        heading(out, "Owner command");
        ui::row(out, "update ID FEE RATING   Change a delivery fee and rating (0 to 50)");
        ui::rule(out, ui::Rule::Middle);
        ui::row(out, "help / ?  Show these commands    q  Quit");
        ui::rule(out, ui::Rule::Bottom);
    }

private:
    void heading(std::ostream& out, std::string_view text) const {
        ui::row(out, ui::styled(text, ui::Style::Bold, color_));
    }
    bool color_;
};

class SpinView : public Renderable {
public:
    SpinView(const DeliveryApp& app, bool color) : app_(app), color_(color) {}
    void render(std::ostream& out) const override {
        Title("Food spinner", color_).render(out);
        ui::rule(out, ui::Rule::Split, 47);
        const auto& choices = app_.spinChoices();
        std::stringstream grid, cart;
        const std::size_t first = app_.spinResult() >= 9
            ? (static_cast<std::size_t>(app_.spinResult()) / 9) * 9 : 0;
        const std::size_t count = std::min<std::size_t>(choices.size() - first, 9);
        if (choices.empty()) grid << "No matching dishes\n";
        else for (std::size_t row = 0; row < 3; ++row) {
            for (int edge = 0; edge < 3; ++edge) {
                for (std::size_t col = 0; col < 3; ++col) {
                    const std::size_t index = first + row * 3 + col;
                    const bool selected = index == static_cast<std::size_t>(app_.spinResult());
                    const std::string label = row * 3 + col < count
                        ? ui::clip(choices[index].item.name + " " + choices[index].item.code, 11) : "";
                    std::string cell;
                    if (edge == 0) cell = "+-----------+";
                    else if (edge == 1) cell = "|" + text::padRight(label, 11) + "|";
                    else cell = "+-----------+";
                    if (selected && color_) {
                        if (edge == 1)
                            cell = ui::styled("|", ui::Style::Warning, color_) + text::padRight(label, 11) +
                                   ui::styled("|", ui::Style::Warning, color_);
                        else cell = ui::styled(cell, ui::Style::Warning, color_);
                    } else if (selected && edge != 1) {
                        cell = "*" + cell.substr(1, cell.size() - 2) + "*";
                    } else if (selected) {
                        cell = "*" + text::padRight(label, 11) + "*";
                    }
                    grid << cell << (col == 2 ? "\n" : " ");
                }
            }
        }
        CartView(app_.session().cart(), color_).render(cart);
        std::string gridLine, cartLine;
        for (;;) {
            const bool hasGrid = static_cast<bool>(std::getline(grid, gridLine));
            const bool hasCart = static_cast<bool>(std::getline(cart, cartLine));
            if (!hasGrid && !hasCart) break;
            ui::columns(out, hasGrid ? gridLine : "", 47, hasCart ? cartLine : "");
        }
        ui::rule(out, ui::Rule::SplitBottom, 47);
        if (app_.spinResult() >= 0 && static_cast<std::size_t>(app_.spinResult()) < choices.size()) {
            const auto& hit = choices[static_cast<std::size_t>(app_.spinResult())];
            const std::string selected = "Selected: " + std::to_string(hit.restaurant.id) + " " +
                hit.restaurant.name + " / " + hit.item.name + "  " + hit.item.code + " " +
                ui::formatPrice(hit.item.price);
            ui::row(out, ui::clip(selected, ui::kContentWidth));
        }
        const std::string budget = app_.spinBudget() < 0 ? "any price" : "up to $" + std::to_string(app_.spinBudget());
        ui::row(out, "Settings: " + budget + (app_.spinVeg() ? ", vegetarian" : ", all dishes"));
        ui::rule(out, ui::Rule::Bottom);
        CommandBar(Feedback{app_.message(), ui::Style::Plain}, color_,
            {"A1x2  Add to cart    pay  Check out    reset cart  Clear cart",
             "start  Spin    budget 100    veg    all  Clear filters    b  Back"},
            "Spin > ").render(out);
    }
private:
    const DeliveryApp& app_;
    bool color_;
};

class CheckoutView : public Renderable {
public:
    CheckoutView(const DeliveryApp& app, bool color) : app_(app), color_(color) {}

    void render(std::ostream& out) const override {
        const OrderSession& session = app_.session();
        const int subtotal = session.cart().total();
        const int deliveryFee = session.restaurant().deliveryFee;
        const int totalWithoutRose = subtotal + deliveryFee;
        const int totalWithRose = totalWithoutRose + DeliveryApp::kRosePrice;
        Title("Checkout", color_, &session.restaurant().name).render(out);
        ui::rule(out, ui::Rule::Middle);
        for (const auto& row : orderRows(session.cart().lines(), ui::kContentWidth, color_)) {
            ui::row(out, row);
        }
        ui::rule(out, ui::Rule::Middle);
        ui::row(out, ui::amountRow("Subtotal", ui::formatPrice(subtotal), ui::kContentWidth, color_));
        ui::row(out, ui::amountRow("Delivery fee", ui::formatPrice(deliveryFee), ui::kContentWidth, color_));
        ui::row(out, ui::amountRow("Total without rose", ui::formatPrice(totalWithoutRose), ui::kContentWidth, color_));
        ui::rule(out, ui::Rule::Middle);
        ui::row(out, ui::styled("Add a rose to your delivery?", ui::Style::Bold, color_));
        ui::row(out, ui::amountRow("Rose add-on (optional)", "+" + ui::formatPrice(DeliveryApp::kRosePrice), ui::kContentWidth, color_));
        ui::row(out, ui::amountRow("Total with rose", ui::formatPrice(totalWithRose), ui::kContentWidth, color_));
        ui::rule(out, ui::Rule::Bottom);
    }

private:
    const DeliveryApp& app_;
    bool color_;
};

}  // namespace

DeliveryApp::DeliveryApp(const std::vector<Restaurant>& restaurants, int pageSize, bool color)
    : data_(restaurants), color_(color), pageSize_(pageSize) {
    auto panel = std::make_unique<RestaurantPanel>(data_, pageSize, feedback_, color_);
    restaurantPanel_ = panel.get();
    screen_.addComponent(std::move(panel));

    auto menuPanel = std::make_unique<MenuPanel>(session_, feedback_, color_, pageSize_);
    menuPanel_ = menuPanel.get();
    menuScreen_.addComponent(std::move(menuPanel));

    checkoutScreen_.addComponent(std::make_unique<CheckoutView>(*this, color_));
    checkoutScreen_.addComponent(std::make_unique<CommandBar>(feedback_, color_,
        std::initializer_list<std::string_view>{"y  Add rose (+$50) and pay    n  Pay without rose    b  Back"},
        "Checkout > "));

    receiptScreen_.addComponent(std::make_unique<Title>("Receipt", color_, &receipt_.restaurant));
    receiptScreen_.addComponent(std::make_unique<ReceiptView>(receipt_, color_));
    receiptScreen_.addComponent(std::make_unique<CommandBar>(feedback_, color_,
        std::initializer_list<std::string_view>{"Press Enter to return to restaurants."}, "Receipt > "));

    helpScreen_.addComponent(std::make_unique<Title>("Help", color_));
    helpScreen_.addComponent(std::make_unique<HelpView>(color_));
    helpScreen_.addComponent(std::make_unique<CommandBar>(feedback_, color_,
        std::initializer_list<std::string_view>{"Press Enter or type b to go back."}, "Help > "));

    auto historyPanel = std::make_unique<HistoryPanel>(history_, pageSize_, feedback_, color_);
    historyPanel_ = historyPanel.get();
    historyScreen_.addComponent(std::move(historyPanel));

    historyDetailScreen_.addComponent(
        std::make_unique<HistoryDetailPanel>(selectedHistoryOrder_, feedback_, color_));
    grandTotalScreen_.addComponent(std::make_unique<GrandTotalPanel>(history_, feedback_, color_));
    spinScreen_.addComponent(std::make_unique<SpinView>(*this, color_));
}

bool DeliveryApp::openHistoryOrder(std::string_view code) {
    const OrderRecord* found = history_.findByCode(code);
    if (!found) return false;
    selectedHistoryOrder_ = *found;
    return true;
}

void DeliveryApp::setPageSize(int pageSize) {
    if (pageSize < 1 || pageSize > 8) throw std::invalid_argument("Page size must be 1..8");
    restaurantPanel_->table().setPageSize(pageSize);
    menuPanel_->list().setPageSize(pageSize);
    historyPanel_->list().setPageSize(pageSize);
    pageSize_ = pageSize;
}

void DeliveryApp::setMessage(std::string message, ui::Style style) {
    feedback_ = {std::move(message), style};
}

void DeliveryApp::checkout(bool addRose) {
    const Restaurant restaurant = session_.restaurant();
    std::vector<CartLine> lines = session_.cart().lines();
    const int deliveryFee = restaurant.deliveryFee;
    const int roseFee = addRose ? kRosePrice : 0;
    const std::string note = addRose
        ? "\xE8\xAE\x93\xE8\x8A\xB1\xE4\xBB\xA3\xE6\x9B\xBF\xE6\x88\x91\xE9\x99\xAA\xE5\x9C\xA8\xE4\xBD\xA0\xE6\x97\x81\xE9\x82\x8A"
        : "\xE4\xB8\x80\xE5\x80\x8B\xE4\xBA\xBA\xE4\xB9\x9F\xE8\xA6\x81\xE5\xA5\xBD\xE5\xA5\xBD\xE7\x94\x9F\xE6\xB4\xBB";
    const int total = session_.cart().total() + deliveryFee + roseFee;
    const int number = session_.placeOrder();
    const std::string code = makeOrderCode(restaurant.id, number);
    history_.add(OrderRecord{number, code, restaurant, lines, total, deliveryFee, roseFee, note});
    receipt_ = Receipt{restaurant.name, std::move(lines), total, number, code, deliveryFee, roseFee, note};
    showPage(Page::Receipt);
}

void DeliveryApp::showPhoneMenu() {
    constexpr int quietZone = 4;
    const auto code = encodeQr(menuQrText(session_.restaurant().name, session_.menu()),
                               QrErrorCorrection::Low);
    const int width = code.size + 2 * quietZone;
    if (width > ui::kWidth) throw std::length_error("The QR code exceeds the screen width.");

    qrLines_ = renderQr(code, color_, quietZone);
    const int indent = (ui::kWidth - width) / 2;
    for (auto& line : qrLines_) line.insert(0, indent, ' ');
    setMessage("");
    showPage(Page::Qr);
}

void DeliveryApp::renderPhoneMenu(std::ostream& out) const {
    Title("Phone menu", color_, &session_.restaurant().name).render(out);
    ui::rule(out, ui::Rule::Bottom);
    out << '\n';
    for (const auto& line : qrLines_) out << line << '\n';
    out << "\n  Scan with your phone camera to read the menu.\n";
    CommandBar(feedback_, color_, {"Press Enter or type b to go back to the menu."},
               "Phone menu > ").render(out);
}

void DeliveryApp::render(std::ostream& out) const {
    switch (page_) {
        case Page::Restaurants: screen_.render(out); break;
        case Page::Menu: menuScreen_.render(out); break;
        case Page::Checkout: checkoutScreen_.render(out); break;
        case Page::Receipt: receiptScreen_.render(out); break;
        case Page::Help: helpScreen_.render(out); break;
        case Page::Qr: renderPhoneMenu(out); break;
        case Page::History: historyScreen_.render(out); break;
        case Page::HistoryDetail: historyDetailScreen_.render(out); break;
        case Page::GrandTotal: grandTotalScreen_.render(out); break;
        case Page::Spin: spinScreen_.render(out); break;
    }
}
