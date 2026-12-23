#include "Panel/Menu/MenuList.h"
#include "Order/SplitBill.h"
#include "Util/TextWidth.h"

#include <algorithm>
#include <string>
#include <utility>

namespace {

constexpr std::size_t kMenuRows = 10;

std::string tagsFor(const MenuItem& item) {
    std::string tags;
    for (const auto& tag : item.tags) tags += " [" + text::singleLine(tag) + "]";
    return tags;
}

std::vector<std::string> itemRows(const MenuItem& item, bool color, int remaining) {
    const int codeWidth = std::max(4, text::displayWidth(item.code));
    const bool unavailable = item.soldOut || remaining == 0;
    const std::string price = ui::formatPrice(item.price);
    const std::string stock = unavailable ? "0 sold out" : std::to_string(remaining);
    const int priceWidth = std::max(8, text::displayWidth(price));
    const int stockWidth = 12;
    const int nameWidth = kMenuContentWidth - codeWidth - priceWidth - stockWidth - 3;
    const std::string tags = tagsFor(item);
    const std::string name = text::singleLine(item.name);
    const bool tagsFit = text::displayWidth(name + tags) <= nameWidth;
    auto itemLabel = ui::styled(ui::clip(name, nameWidth),
                                unavailable ? ui::Style::Dim : ui::Style::Plain, color);
    if (tagsFit) itemLabel += ui::styled(tags, ui::Style::Warning, color);
    const int gap = nameWidth - text::displayWidth(itemLabel);
    const auto code = ui::styled(text::padRight(item.code, codeWidth),
                                 unavailable ? ui::Style::Dim : ui::Style::Bold, color);
    const auto amount = ui::styled(text::padLeft(price, priceWidth),
                                   unavailable ? ui::Style::Dim : ui::Style::Bold, color);
    std::vector<std::string> rows{code + " " + itemLabel +
                                 std::string(static_cast<std::size_t>(gap + 1), ' ') + amount + " " +
                                 ui::styled(text::padLeft(stock, stockWidth),
                                     unavailable ? ui::Style::Dim : ui::Style::Plain, color)};
    if (!tagsFit && !tags.empty()) {
        rows.push_back(std::string(static_cast<std::size_t>(codeWidth), ' ') +
                       ui::styled(ui::clip(tags, kMenuContentWidth - codeWidth),
                                  ui::Style::Warning, color));
    }
    return rows;
}

}  // namespace

std::vector<std::string> orderRows(const std::vector<CartLine>& lines, int width, bool color) {
    std::vector<std::string> rows;
    for (const auto& line : lines) {
        const std::string prefix = std::to_string(line.quantity) + ui::kTimes;
        const std::string amount = ui::formatPrice(line.subtotal());
        const int nameWidth = width - text::displayWidth(prefix) - text::displayWidth(amount) - 2;
        const auto name = ui::wrap(line.name, nameWidth);
        const std::string indent(static_cast<std::size_t>(text::displayWidth(prefix)), ' ');
        rows.push_back(ui::amountRow(prefix + name.front(), amount, width, color));
        for (std::size_t i = 1; i < name.size(); ++i) rows.push_back(indent + name[i]);
        if (!line.note.empty()) {
            for (const auto& note : ui::wrap("Note: " + line.note, width - 2))
                rows.push_back("  " + ui::styled(note, ui::Style::Dim, color));
        }
    }
    return rows;
}

void MenuList::setPageSize(int pageSize) {
    if (pageSize < 1 || pageSize > 8) throw std::invalid_argument("Page size must be 1..8");
    pageSize_ = pageSize;
    firstPage();
}

std::vector<std::vector<std::string>> MenuList::pages() const {
    std::vector<std::vector<std::string>> result(1);
    if (menu_.empty()) {
        result.back().push_back("This restaurant has no menu yet.");
        return result;
    }

    int itemsOnPage = 0;
    std::string currentCategory;
    bool hasCategory = false;
    for (const auto& item : menu_.items()) {
        const std::string category = item.category.empty() ? "Items" : item.category;
        const bool newCategory = !hasCategory || category != currentCategory;
        if (itemsOnPage >= pageSize_) {
            result.emplace_back();
            itemsOnPage = 0;
            hasCategory = false;
        }

        const bool needsHeading = !hasCategory || newCategory;
        auto rows = itemRows(item, color_, cart_ ? cart_->remaining(item, menu_) :
                             (item.soldOut ? 0 : item.stock));
        if (ratings_ && session_ && session_->isOpen()) {
            if (const auto rating = ratings_->find(session_->restaurant().id, item.code)) {
                const int codeWidth = std::max(4, text::displayWidth(item.code));
                std::string label = "[" + ItemRatingStore::badge(rating->score) + "]";
                if (!rating->note.empty()) label += " " + text::singleLine(rating->note);
                const ui::Style style = rating->score >= 4 ? ui::Style::Success
                    : rating->score <= 2 ? ui::Style::Warning : ui::Style::Dim;
                rows.push_back(std::string(static_cast<std::size_t>(codeWidth + 1), ' ') +
                               ui::styled(ui::clip(label, kMenuContentWidth - codeWidth - 1),
                                          style, color_));
            }
        }
        auto& page = result.back();
        if (needsHeading) {
            page.push_back(ui::styled(ui::clip(category, kMenuContentWidth), ui::Style::Bold, color_));
            currentCategory = category;
            hasCategory = true;
        }
        for (auto& row : rows) page.push_back(std::move(row));
        ++itemsOnPage;
    }
    return result;
}

bool MenuList::turnPage(bool forward) {
    const auto last = pages().size() - 1;
    page_ = std::min(page_, last);
    if (forward && page_ < last) {
        ++page_;
    } else if (!forward && page_ > 0) {
        --page_;
    } else {
        return false;
    }
    return true;
}

void MenuList::render(std::ostream& out) const {
    const auto all = pages();
    const auto current = std::min(page_, all.size() - 1);
    std::string heading = "Menu";
    if (all.size() > 1)
        heading += "  " + std::to_string(current + 1) + " / " + std::to_string(all.size());
    out << ui::styled(heading, ui::Style::Bold, color_) << "\n";
    out << text::padLeft("Price", kMenuContentWidth - 13) << text::padLeft("Remaining", 13) << '\n';
    for (const auto& row : all[current]) out << row << '\n';
}

void CartView::render(std::ostream& out) const {
    const int count = cart_.itemCount();
    out << ui::amountRow(ui::styled("Your cart", ui::Style::Bold, color_),
                     std::to_string(count) + (count == 1 ? " item" : " items"), kCartContentWidth, color_)
        << '\n';
    int discount = 0;
    if (session_ && session_->coupon()) {
        const auto& coupon = *session_->coupon();
        const auto disc = session_->currentDiscount();
        discount = disc.totalSaved();
        if (discount > 0) {
            out << ui::amountRow(
                       ui::styled("Coupon " + coupon.code, ui::Style::Success, color_),
                       "-" + ui::formatPrice(discount), kCartContentWidth, color_)
                << '\n';
        } else {
            out << ui::styled(
                       ui::clip("Coupon " + coupon.code + " ($" +
                                    std::to_string(coupon.minSubtotal) + "+)",
                                kCartContentWidth),
                       ui::Style::Dim, color_)
                << '\n';
        }
    }
    if (session_ && !cart_.empty()) {
        // What will be paid, so a budget can be checked before pay. Same
        // formula as DeliveryApp::checkout without the optional rose.
        const int fee = session_->restaurant().deliveryFee;
        out << ui::amountRow("Total + " + ui::formatPrice(fee) + " delivery",
                             ui::formatPrice(std::max(0, cart_.total() + fee - discount)), kCartContentWidth,
                             color_)
            << '\n';
    } else {
        out << ui::amountRow("Total", ui::formatPrice(cart_.total()), kCartContentWidth, color_) << '\n';
    }
    out << '\n';
    if (cart_.empty()) out << ui::styled("Your cart is empty.", ui::Style::Dim, color_) << '\n';
    for (const auto& row : orderRows(cart_.lines(), kCartContentWidth, color_)) out << row << '\n';
}

void ReceiptView::render(std::ostream& out) const {
    std::string order = std::to_string(receipt_.number);
    if (order.size() < 3) order.insert(0, 3 - order.size(), '0');
    std::string heading = "Order #" + order;
    if (!receipt_.code.empty()) heading += std::string(ui::kDot) + receipt_.code;
    ui::rule(out, ui::Rule::Middle);
    ui::row(out, ui::styled(heading, ui::Style::Bold, color_));
    ui::row(out, "Thank you for ordering!");
    if (receipt_.waitMinutes > 0) {
        const int ahead = receipt_.ordersAhead;
        ui::row(out, "Pick-up number " + receipt_.code + ": ready in about " +
                         std::to_string(receipt_.waitMinutes) + " min (" + std::to_string(ahead) +
                         (ahead == 1 ? " order" : " orders") + " ahead)");
    }
    ui::rule(out, ui::Rule::Middle);
    for (const auto& row : orderRows(receipt_.lines, ui::kContentWidth, color_)) ui::row(out, row);
    ui::rule(out, ui::Rule::Middle);
    ui::row(out, ui::amountRow("Delivery fee", ui::formatPrice(receipt_.deliveryFee), ui::kContentWidth, color_));
    if (receipt_.discount > 0) {
        const std::string label = receipt_.couponCode.empty()
            ? "Coupon discount"
            : "Coupon (" + receipt_.couponCode + ")";
        ui::row(out, ui::amountRow(label, "-" + ui::formatPrice(receipt_.discount),
                                   ui::kContentWidth, color_));
    }
    if (receipt_.roseFee > 0) {
        ui::row(out, ui::amountRow("Rose add-on", ui::formatPrice(receipt_.roseFee), ui::kContentWidth, color_));
    }
    ui::rule(out, ui::Rule::Middle);
    ui::row(out, ui::amountRow("Total paid", ui::formatPrice(receipt_.total), ui::kContentWidth, color_));
    if (receipt_.splitPeople > 1) {
        const SplitBill bill = splitBill(receipt_.total, receipt_.splitPeople);
        const std::string label = "Split " + std::to_string(receipt_.splitPeople) + " ways: ";
        const auto shareRow = [&](const std::string& who, int amount) {
            ui::row(out, ui::amountRow(label + who, ui::formatPrice(amount), ui::kContentWidth, color_));
        };
        const auto people = [](int count) {
            return std::to_string(count) + (count == 1 ? " person pays" : " people pay each");
        };
        if (bill.payingMore > 0) {
            shareRow(people(bill.payingMore), bill.share + 1);
            shareRow(people(receipt_.splitPeople - bill.payingMore), bill.share);
        } else {
            shareRow("everyone pays", bill.share);
        }
    }
    if (receipt_.dealSavings > 0) {
        ui::row(out, ui::styled("Set meals saved you " + ui::formatPrice(receipt_.dealSavings) +
                                    " against ordering their dishes one by one.",
                                ui::Style::Success, color_));
    }
    if (!receipt_.note.empty()) {
        ui::rule(out, ui::Rule::Middle);
        for (const auto& line : ui::wrap("Note: " + receipt_.note, ui::kContentWidth)) {
            ui::row(out, ui::styled(line, ui::Style::Dim, color_));
        }
    }
    if (receipt_.blindBox) {
        ui::rule(out, ui::Rule::Middle);
        const std::string chance = std::to_string(receipt_.figureChance) + "%";
        const std::string result = receipt_.figureName.empty()
            ? "Blind box: empty this time (" + chance + ")"
            : "Blind box: " + receipt_.figureName + "  (" + receipt_.figureRarity + ", " + chance + ")" +
                  (receipt_.figureNew ? "  NEW!" : "");
        ui::row(out, ui::styled(result, ui::Style::Bold, color_));
        for (const auto& line : ui::wrap(receipt_.figureMessage, ui::kContentWidth)) ui::row(out, line);
        ui::row(out, ui::styled("Type figures to see your collection and every chance.", ui::Style::Dim, color_));
    }
    ui::rule(out, ui::Rule::Bottom);
}
