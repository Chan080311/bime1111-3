#include "Panel/History/HistoryPanel.h"
#include "Panel/Component/Terminal.h"
#include "Panel/Component/Title.h"
#include "Panel/Menu/MenuList.h"
#include "Util/TextWidth.h"

#include <algorithm>
#include <iomanip>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace {

constexpr int kOrderCodeWidth = 10;
constexpr int kItemsWidth = 9;
constexpr int kTotalWidth = 9;
constexpr int kNameWidth = ui::kContentWidth - kOrderCodeWidth - kItemsWidth - kTotalWidth - 6;

void tableRow(std::ostream& out, std::string_view code, std::string_view restaurant,
              std::string_view items, std::string_view total, bool heading, bool color) {
    const ui::Style label = heading ? ui::Style::Bold : ui::Style::Plain;
    ui::row(out,
            ui::styled(text::padRight(ui::clip(code, kOrderCodeWidth), kOrderCodeWidth),
                       heading ? ui::Style::Bold : ui::Style::Warning, color) +
                "  " +
                ui::styled(text::padRight(ui::clip(restaurant, kNameWidth), kNameWidth), label, color) +
                "  " + ui::styled(text::padLeft(items, kItemsWidth), label, color) +
                "  " + ui::styled(text::padLeft(total, kTotalWidth), ui::Style::Bold, color));
}

}  // namespace

HistoryList::HistoryList(const OrderHistory& history, int pageSize, bool color)
    : history_(history), pageSize_(pageSize), color_(color) {
    if (pageSize < 1 || pageSize > 8) throw std::invalid_argument("Page size must be 1..8");
}

int HistoryList::getTotalPages() const {
    const std::size_t count = history_.size();
    return std::max(1, static_cast<int>((count + pageSize_ - 1) / pageSize_));
}

int HistoryList::getCurrentPage() const { return std::min(page_, getTotalPages()); }
void HistoryList::nextPage() { page_ = std::min(page_ + 1, getTotalPages()); }
void HistoryList::prevPage() { page_ = std::max(1, getCurrentPage() - 1); }
void HistoryList::firstPage() { page_ = 1; }

void HistoryList::setPageSize(int pageSize) {
    if (pageSize < 1 || pageSize > 8) throw std::invalid_argument("Page size must be 1..8");
    pageSize_ = pageSize;
    firstPage();
}

std::vector<OrderRecord> HistoryList::getCurrentItems() const {
    const auto all = history_.newestFirst();
    const auto first = std::min(all.size(), static_cast<std::size_t>(getCurrentPage() - 1) * pageSize_);
    const auto last = std::min(all.size(), first + pageSize_);
    return {all.begin() + first, all.begin() + last};
}

void HistoryList::render(std::ostream& out) const {
    ui::rule(out, ui::Rule::Middle);
    tableRow(out, "Order ID", "Restaurant", "Items", "Total", true, color_);
    const auto items = getCurrentItems();
    if (items.empty()) ui::row(out, "No past orders yet.");
    for (const auto& record : items) {
        const int count = record.itemCount();
        tableRow(out, record.code, record.restaurant.name,
                 std::to_string(count) + (count == 1 ? " item" : " items"),
                 ui::formatPrice(record.total), false, color_);
    }
    ui::rule(out, ui::Rule::Middle);
    std::string footer = "Page " + std::to_string(getCurrentPage()) + " / " + std::to_string(getTotalPages());
    if (!history_.empty()) {
        footer += std::string(ui::kDot) + std::to_string(history_.size()) +
                  (history_.size() == 1 ? " order" : " orders");
    }
    ui::row(out, ui::styled(footer, ui::Style::Dim, color_));
    ui::rule(out, ui::Rule::Bottom);
}

HistoryPanel::HistoryPanel(const OrderHistory& history, int pageSize, const Feedback& feedback, bool color) {
    addComponent(std::make_unique<Title>("History", color));
    auto list = std::make_unique<HistoryList>(history, pageSize, color);
    list_ = list.get();
    addComponent(std::move(list));
    addComponent(std::make_unique<CommandBar>(feedback, color,
        std::initializer_list<std::string_view>{
            "Order ID (e.g. 101A01)  View order    n / p  Pages    show 8  Page size",
            "grand total  Spending summary    b  Back    help  Commands    q  Quit"
        }, "History > "));
}

void HistoryDetailView::render(std::ostream& out) const {
    std::string orderNum = std::to_string(record_.number);
    if (orderNum.size() < 3) orderNum.insert(0, 3 - orderNum.size(), '0');
    ui::rule(out, ui::Rule::Middle);
    ui::row(out, ui::styled(ui::clip("Order " + record_.code + ui::kDot + "#" + orderNum, ui::kContentWidth),
                            ui::Style::Bold, color_));
    ui::row(out, ui::clip("Restaurant #" + std::to_string(record_.restaurant.id) + ui::kDot +
                          record_.restaurant.name, ui::kContentWidth));
    ui::rule(out, ui::Rule::Middle);
    for (const auto& row : orderRows(record_.lines, ui::kContentWidth, color_)) ui::row(out, row);
    ui::rule(out, ui::Rule::Middle);
    ui::row(out, ui::amountRow("Delivery fee", ui::formatPrice(record_.deliveryFee), ui::kContentWidth, color_));
    if (record_.discount > 0) {
        const std::string label = record_.couponCode.empty()
            ? "Coupon discount"
            : "Coupon (" + record_.couponCode + ")";
        ui::row(out, ui::amountRow(label, "-" + ui::formatPrice(record_.discount), ui::kContentWidth, color_));
    }
    if (record_.roseFee > 0) {
        ui::row(out, ui::amountRow("Rose add-on", ui::formatPrice(record_.roseFee), ui::kContentWidth, color_));
    }
    ui::rule(out, ui::Rule::Middle);
    ui::row(out, ui::amountRow("Total paid", ui::formatPrice(record_.total), ui::kContentWidth, color_));
    if (!record_.note.empty()) {
        ui::rule(out, ui::Rule::Middle);
        for (const auto& line : ui::wrap("Note: " + record_.note, ui::kContentWidth)) {
            ui::row(out, ui::styled(line, ui::Style::Dim, color_));
        }
    }
    ui::rule(out, ui::Rule::Bottom);
}

HistoryDetailPanel::HistoryDetailPanel(const OrderRecord& record, const Feedback& feedback, bool color) {
    addComponent(std::make_unique<Title>("Order Details", color, &record.restaurant.name));
    addComponent(std::make_unique<HistoryDetailView>(record, color));
    addComponent(std::make_unique<CommandBar>(feedback, color,
        std::initializer_list<std::string_view>{
            "Press Enter or type b to return to history.    help  Commands    q  Quit"
        }, "History > "));
}

namespace {

class GrandTotalView : public Renderable {
public:
    GrandTotalView(const OrderHistory& history, bool color) : history_(history), color_(color) {}

    void render(std::ostream& out) const override {
        std::map<std::string, int> categorySpending;
        int totalSpent = 0;
        int deliveryFees = 0;
        int roseFees = 0;
        int discounts = 0;
        int beforeCoupons = 0;
        for (const auto& order : history_.newestFirst()) {
            totalSpent += order.total;
            deliveryFees += order.deliveryFee;
            roseFees += order.roseFee;
            discounts += order.discount;
            beforeCoupons += order.deliveryFee + order.roseFee;
            for (const auto& line : order.lines) {
                const std::string category = line.category.empty() ? "Uncategorized" : line.category;
                categorySpending[category] += line.subtotal();
                beforeCoupons += line.subtotal();
            }
        }

        ui::rule(out, ui::Rule::Middle);
        ui::row(out, ui::amountRow("Total spent", ui::formatPrice(totalSpent), ui::kContentWidth, color_));
        if (discounts > 0) {
            ui::row(out, ui::amountRow("Before coupons", ui::formatPrice(beforeCoupons), ui::kContentWidth, color_));
            ui::row(out, ui::amountRow("Saved with coupons", "-" + ui::formatPrice(discounts),
                                       ui::kContentWidth, color_));
        }
        ui::rule(out, ui::Rule::Middle);
        // Shares are of the spending before coupons, so they add up to 100%.
        ui::row(out, ui::styled(discounts > 0 ? "Spending by category (before coupons)" : "Spending by category",
                                ui::Style::Bold, color_));
        if (history_.empty()) ui::row(out, "No completed orders yet.");
        auto amountAndShare = [beforeCoupons](int amount) {
            std::ostringstream value;
            value << ui::formatPrice(amount) << "  (" << std::fixed << std::setprecision(1)
                  << (beforeCoupons == 0 ? 0.0 : 100.0 * amount / beforeCoupons) << "%)";
            return value.str();
        };
        for (const auto& entry : categorySpending) {
            ui::row(out, ui::amountRow(ui::clip(entry.first, ui::kContentWidth - 24),
                                       amountAndShare(entry.second), ui::kContentWidth, color_));
        }
        ui::row(out, ui::amountRow("Delivery fee", amountAndShare(deliveryFees), ui::kContentWidth, color_));
        if (roseFees > 0) {
            ui::row(out, ui::amountRow("Rose add-on", amountAndShare(roseFees), ui::kContentWidth, color_));
        }
        ui::rule(out, ui::Rule::Bottom);
    }

private:
    const OrderHistory& history_;
    bool color_;
};

}  // namespace

GrandTotalPanel::GrandTotalPanel(const OrderHistory& history, const Feedback& feedback, bool color) {
    addComponent(std::make_unique<Title>("Grand Total", color));
    addComponent(std::make_unique<GrandTotalView>(history, color));
    addComponent(std::make_unique<CommandBar>(feedback, color,
        std::initializer_list<std::string_view>{"Press Enter or type b to return to history."},
        "Grand total > "));
}
