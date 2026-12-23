#include "DeliveryApp.h"
#include "Order/ReceiptExport.h"
#include "Panel/Component/Title.h"
#include "Qr/MenuQrText.h"
#include "Qr/QrCode.h"
#include "Util/TextWidth.h"

#include <algorithm>
#include <memory>
#include <random>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {

class HelpView : public Renderable {
public:
    explicit HelpView(bool color) : color_(color) {}

    void render(std::ostream& out) const override {
        ui::rule(out, ui::Rule::Middle);
        heading(out, "Browse restaurants");
        ui::row(out, "ID / open ID       Open a menu by restaurant ID");
        ui::row(out, "n / p / show 1..8  Pages / set items shown per page");
        ui::row(out, "fee 30 / rating 4.5  Filter by max delivery fee / min rating");
        ui::row(out, "sort id|fee|rating / clear  Change sort order / clear filters");
        ui::row(out, "history / stats    View past orders / sales & peak-hour chart");
        ui::row(out, "resume / last / fav  Continue draft / reorder last / top favorites");
        ui::row(out, "figures            Panda figure collection and blind-box chances");
        ui::rule(out, ui::Rule::Middle);
        heading(out, "Order from a menu");
        ui::row(out, "A1x2 B1 #no ice    Add items (x2 or *2 for quantity, # for a note)");
        ui::row(out, "again              Add your last order from this restaurant again");
        ui::row(out, "coupon CODE / coupons  Apply a discount code (or coupon clear)");
        ui::row(out, "u / reset cart / pay  Undo / clear cart / check out (saved to CSV)");
        ui::row(out, "y / n / b          Add rose (+$50) / skip (or Enter) / back at checkout");
        ui::row(out, "rate / save        On the receipt: rate each dish / save the receipt as text");
        ui::row(out, "split 3            On the receipt: split the total between 3 people (split 1 to undo)");
        ui::row(out, "qr / b / n / p     Phone menu / back / next or prev menu page");
        ui::row(out, "combo 300 for 2    Suggest meals in budget (veg / mild optional)");
        ui::row(out, "lang en            Menu language: zh en ja ko de es th vi id");
        ui::rule(out, ui::Rule::Middle);
        heading(out, "Order history, analytics & merchant admin");
        ui::row(out, "101A01 / reorder   View order details or load a past order into cart");
        ui::row(out, "grand total        View total spending and item breakdown");
        ui::row(out, "stats [ID] / export  View sales & peak-hour chart or export CSV");
        ui::row(out, "admin              Merchant panel (PIN required): prices, stock and new dishes");
        ui::row(out, "update ID FEE RATING   In admin: change a delivery fee and rating (0 to 50)");
        ui::rule(out, ui::Rule::Middle);
        ui::row(out, "help / ?  Show these commands    q  Quit (auto-saves active cart)");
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
        CartView(app_.session(), color_).render(cart);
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
                ui::formatPrice(hit.item.price) + " + " + ui::formatPrice(hit.restaurant.deliveryFee) +
                " delivery";
            ui::row(out, ui::clip(selected, ui::kContentWidth));
        }
        const std::string budget = app_.spinBudget() < 0 ? "any price" : "up to $" + std::to_string(app_.spinBudget()) + " with delivery";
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
        const CouponDiscount coupon = session.currentDiscount();
        const int discount = coupon.totalSaved();
        // Same formula as DeliveryApp::checkout, so this is what will be charged.
        const int totalWithoutRose = std::max(0, subtotal + deliveryFee - discount);
        const int totalWithRose = std::max(0, subtotal + deliveryFee + DeliveryApp::kRosePrice - discount);
        Title("Checkout", color_, &session.restaurant().name).render(out);
        ui::rule(out, ui::Rule::Middle);
        for (const auto& row : orderRows(session.cart().lines(), ui::kContentWidth, color_)) {
            ui::row(out, row);
        }
        ui::rule(out, ui::Rule::Middle);
        ui::row(out, ui::amountRow("Subtotal", ui::formatPrice(subtotal), ui::kContentWidth, color_));
        ui::row(out, ui::amountRow("Delivery fee", ui::formatPrice(deliveryFee), ui::kContentWidth, color_));
        if (discount > 0) {
            ui::row(out, ui::amountRow("Coupon (" + coupon.code + ")", "-" + ui::formatPrice(discount),
                                       ui::kContentWidth, color_));
        }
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

class RateView : public Renderable {
public:
    RateView(const DeliveryApp& app, bool color) : app_(app), color_(color) {}

    void render(std::ostream& out) const override {
        const CartLine* item = app_.currentRateItem();
        ui::rule(out, ui::Rule::Middle);
        if (!item) {
            ui::row(out, "No dishes left to rate.");
            ui::rule(out, ui::Rule::Bottom);
            return;
        }
        const std::string progress = "Dish " + std::to_string(app_.rateIndex() + 1) +
                                     " / " + std::to_string(app_.rateCount());
        ui::row(out, ui::styled(progress, ui::Style::Bold, color_));
        wrapped(out, item->code + "  " + item->name, ui::Style::Plain);
        if (!item->note.empty()) wrapped(out, "Order note: " + item->note, ui::Style::Dim);
        if (const auto prev = app_.ratings().find(app_.rateRestaurantId(), item->code)) {
            std::string prevText = "Previous rating: [" + ItemRatingStore::badge(prev->score) + "]";
            if (!prev->note.empty()) prevText += " " + prev->note;
            const ui::Style style = prev->score >= 4 ? ui::Style::Success
                : prev->score <= 2 ? ui::Style::Warning : ui::Style::Dim;
            wrapped(out, prevText, style);
        }
        ui::rule(out, ui::Rule::Middle);
        ui::row(out, "4-5 = BUY again   3 = OK   1-2 = SKIP / avoid next time");
        ui::row(out, "Example: 5 #great broth    or    1 #too salty");
        ui::rule(out, ui::Rule::Bottom);
    }

private:
    /// Names and notes can be any length, and ui::row needs text that fits.
    void wrapped(std::ostream& out, const std::string& value, ui::Style style) const {
        for (const auto& line : ui::wrap(value, ui::kContentWidth)) {
            ui::row(out, ui::styled(line, style, color_));
        }
    }

    const DeliveryApp& app_;
    bool color_;
};

}  // namespace

DeliveryApp::DeliveryApp(const std::vector<Restaurant>& restaurants, int pageSize, bool color)
    : data_(restaurants), color_(color), pageSize_(pageSize) {
    auto panel = std::make_unique<RestaurantPanel>(data_, pageSize, feedback_, color_);
    restaurantPanel_ = panel.get();
    screen_.addComponent(std::move(panel));

    auto menuPanel = std::make_unique<MenuPanel>(session_, feedback_, color_, pageSize_, &ratings_);
    menuPanel_ = menuPanel.get();
    menuScreen_.addComponent(std::move(menuPanel));

    checkoutScreen_.addComponent(std::make_unique<CheckoutView>(*this, color_));
    checkoutScreen_.addComponent(std::make_unique<CommandBar>(feedback_, color_,
        std::initializer_list<std::string_view>{"y  Add rose (+$50) and pay    n / Enter  Pay without rose    b  Back"},
        "Checkout > "));

    receiptScreen_.addComponent(std::make_unique<Title>("Receipt", color_, &receipt_.restaurant));
    receiptScreen_.addComponent(std::make_unique<ReceiptView>(receipt_, color_));
    receiptScreen_.addComponent(std::make_unique<CommandBar>(feedback_, color_,
        std::initializer_list<std::string_view>{"rate  Rate dishes    split 3  Split the bill    save  Save as a text file",
                                                "Press Enter to return to restaurants."}, "Receipt > "));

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

    rateScreen_.addComponent(std::make_unique<Title>("Rate your order", color_, &rateRestaurantName_));
    rateScreen_.addComponent(std::make_unique<RateView>(*this, color_));
    rateScreen_.addComponent(std::make_unique<CommandBar>(feedback_, color_,
        std::initializer_list<std::string_view>{"1..5 [#note]  Save rating    s  Skip    b  Finish"},
        "Rate > "));

    auto statsView = std::make_unique<SalesStatsView>(history_, color_);
    statsView_ = statsView.get();
    statsScreen_.addComponent(std::make_unique<Title>("Sales analytics", color_));
    statsScreen_.addComponent(std::move(statsView));
    statsScreen_.addComponent(std::make_unique<CommandBar>(feedback_, color_,
        std::initializer_list<std::string_view>{
            "stats ID  Filter restaurant    all  All restaurants    export  Save CSV",
            "history  Order log    b / Enter  Back    q  Quit"
        }, "Stats > "));

    adminScreen_.addComponent(std::make_unique<Title>("Merchant admin", color_));
    adminScreen_.addComponent(std::make_unique<AdminView>(data_, adminState_, color_));
    adminScreen_.addComponent(std::make_unique<CommandBar>(feedback_, color_,
        std::initializer_list<std::string_view>{
            "open ID  Select store    price A1 50  Edit price    soldout A1  Toggle stock",
            "restock A1 10  Add stock    setstock A1 20  Set stock    update 107 30 45  Fee & rating",
            "additem A9 50 20 \"Rice\" \"New dish\"    lock / b / q"
        }, "Admin > "));

    auto favoritesView = std::make_unique<FavoritesView>(history_, color_);
    favoritesView_ = favoritesView.get();
    favoritesScreen_.addComponent(std::make_unique<Title>("Quick favorites", color_));
    favoritesScreen_.addComponent(std::move(favoritesView));
    favoritesScreen_.addComponent(std::make_unique<CommandBar>(feedback_, color_,
        std::initializer_list<std::string_view>{
            "1..5  Quick-order favorite dish    last  Reorder latest order",
            "history  Order log    b / Enter  Back    q  Quit"
        }, "Favorites > "));

    figuresScreen_.addComponent(std::make_unique<Title>("Panda figure blind boxes", color_));
    figuresScreen_.addComponent(std::make_unique<FiguresView>(figures_, color_));
    figuresScreen_.addComponent(std::make_unique<CommandBar>(feedback_, color_,
        std::initializer_list<std::string_view>{"b / Enter  Back    q  Quit"}, "Figures > "));
}

void DeliveryApp::configureFigures(const std::string& seriesPath, const std::string& linesPath,
                                   std::string collectionPath) {
    figures_ = FigureCollection(loadFigureSeries(seriesPath, linesPath));
    figuresPath_ = std::move(collectionPath);
    if (!figuresPath_.empty()) figures_.load(figuresPath_);
}

void DeliveryApp::configureStorage(std::string orderLogPath, std::string draftCartPath,
                                   std::string salesReportPath) {
    orderLogPath_ = std::move(orderLogPath);
    draftCartPath_ = std::move(draftCartPath);
    if (!salesReportPath.empty()) salesReportPath_ = std::move(salesReportPath);

    const OrderLoadResult loaded = storage::loadOrders(orderLogPath_);
    skippedJournalLines_ = loaded.skippedLines;
    history_ = OrderHistory{};
    for (const auto& record : loaded.orders) {
        history_.add(record);
    }
    session_.setNextOrderNumber(storage::nextOrderNumber(loaded.orders));
    savedDraft_ = storage::loadDraft(draftCartPath_);
}

void DeliveryApp::configureCoupons(const std::string& couponsPath) {
    coupons_ = coupons::loadCoupons(couponsPath);
}

void DeliveryApp::configureRatings(std::string ratingsPath) {
    ratingsPath_ = std::move(ratingsPath);
    ratings_.loadCsv(ratingsPath_);
}

std::string DeliveryApp::saveReceipt() const {
    if (receiptsDir_.empty()) throw std::runtime_error("Receipts are not saved in this mode.");
    const std::string timestamp = history_.empty() ? "" : history_.newest().timestamp;
    return exportReceiptToFile(receipt_, timestamp, language_, receiptsDir_);
}

bool DeliveryApp::startRatingLatest() {
    pendingRateItems_.clear();
    rateIndex_ = 0;
    rateRestaurantId_ = session_.isOpen() ? session_.restaurant().id
        : (history_.empty() ? 0 : history_.newest().restaurant.id);
    rateRestaurantName_ = receipt_.restaurant;
    std::vector<std::string> seen;
    for (const auto& line : receipt_.lines) {
        bool exists = false;
        for (const auto& code : seen) {
            if (code == line.code) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            seen.push_back(line.code);
            pendingRateItems_.push_back(line);
        }
    }
    if (pendingRateItems_.empty()) return false;
    showPage(Page::Rate);
    return true;
}

const CartLine* DeliveryApp::currentRateItem() const {
    if (rateIndex_ >= pendingRateItems_.size()) return nullptr;
    return &pendingRateItems_[rateIndex_];
}

bool DeliveryApp::advanceRate() {
    if (rateIndex_ < pendingRateItems_.size()) ++rateIndex_;
    return rateIndex_ < pendingRateItems_.size();
}

void DeliveryApp::persistDraft() {
    if (!session_.isOpen() || session_.cart().empty()) {
        discardDraft();
        return;
    }
    DraftCartSnapshot snapshot{session_.restaurant().id, session_.restaurant().name,
                               session_.cart().lines()};
    if (!draftCartPath_.empty()) {
        storage::saveDraft(draftCartPath_, snapshot);
    }
    savedDraft_ = std::move(snapshot);
}

void DeliveryApp::discardDraft() {
    if (!draftCartPath_.empty()) {
        storage::clearDraft(draftCartPath_);
    }
    savedDraft_.reset();
}

CartRestoreResult DeliveryApp::restoreCartItems(const std::vector<CartLine>& items) {
    CartRestoreResult result;
    if (!session_.isOpen()) return result;
    for (const auto& line : items) {
        const MenuItem* item = session_.menu().find(line.code);
        if (!item) {
            result.skippedReasons.push_back(line.code + " is no longer on the menu");
            continue;
        }
        try {
            session_.cart().add(*item, line.quantity, line.note, &session_.menu());
            ++result.restoredLines;
        } catch (const std::invalid_argument& e) {
            result.skippedReasons.push_back(line.code + " (" + e.what() + ")");
        }
    }
    persistDraft();
    return result;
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
    const CouponDiscount applied = session_.currentDiscount();
    const int discount = applied.totalSaved();
    const std::string couponCode = discount > 0 ? applied.code : "";
    const int roseFee = addRose ? kRosePrice : 0;
    const std::string note = addRose
        ? "\xE8\xAE\x93\xE8\x8A\xB1\xE4\xBB\xA3\xE6\x9B\xBF\xE6\x88\x91\xE9\x99\xAA\xE5\x9C\xA8\xE4\xBD\xA0\xE6\x97\x81\xE9\x82\x8A"
        : "\xE4\xB8\x80\xE5\x80\x8B\xE4\xBA\xBA\xE4\xB9\x9F\xE8\xA6\x81\xE5\xA5\xBD\xE5\xA5\xBD\xE7\x94\x9F\xE6\xB4\xBB";
    const int total = std::max(0, session_.cart().total() + deliveryFee + roseFee - discount);
    if (lines.empty()) throw std::logic_error("The cart is empty");
    // What the set meals saved: each deal's dishes at their own prices, minus the deal price.
    int dealSavings = 0;
    if (loadDeals_) {
        for (const auto& deal : loadDeals_(restaurant.id)) {
            for (const auto& line : lines) {
                if (line.code != deal.code) continue;
                const int saved = dealValue(deal, session_.menu()) - line.unitPrice;
                if (saved > 0) dealSavings += saved * line.quantity;
            }
        }
    }
    const int number = session_.nextOrderNumber();
    const std::string code = makeOrderCode(restaurant.id, number);
    const std::string ts = storage::currentTimestamp();
    OrderRecord record{number, code, restaurant, lines, total, deliveryFee, ts, couponCode, discount, roseFee, note};
    if (!orderLogPath_.empty()) {
        storage::appendOrder(orderLogPath_, record);
    }
    session_.placeOrder();
    history_.add(std::move(record));
    discardDraft();
    const KitchenTicket ticket = kitchen_.enqueue(lines);
    receipt_ = Receipt{restaurant.name, std::move(lines), total, number, code, deliveryFee,
                       ticket.ordersAhead, ticket.waitMinutes, couponCode, discount, roseFee, note,
                       false, "", "", 0, false, "", dealSavings, 0};
    if (figures_.active()) {
        const FigureDraw draw = figures_.draw();
        if (!figuresPath_.empty()) figures_.save(figuresPath_);
        receipt_.blindBox = true;
        receipt_.figureMessage = draw.message;
        if (draw.figure) {
            receipt_.figureName = draw.figure->name;
            receipt_.figureRarity = rarityName(draw.figure->rarity);
            receipt_.figureChance = draw.figure->chance;
            receipt_.figureNew = draw.isNew;
        } else {
            receipt_.figureChance = figures_.series().missChance();
        }
    }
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

std::string DeliveryApp::exportSalesReport() const {
    const SalesSummary summary = statsView_->currentSummary();
    if (summary.totalOrders == 0) {
        throw std::logic_error("No sales data to export yet.");
    }
    analytics::exportSalesReportCsv(salesReportPath_, summary);
    return salesReportPath_;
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
        case Page::Stats: statsScreen_.render(out); break;
        case Page::Admin: adminScreen_.render(out); break;
        case Page::Favorites: favoritesScreen_.render(out); break;
        case Page::Figures: figuresScreen_.render(out); break;
        case Page::Rate: rateScreen_.render(out); break;
    }
}
