#include "Order/Cart.h"

#include <stdexcept>
#include <algorithm>
#include <map>

long long Cart::stockUsed(std::string_view code, const Menu& menu) const {
    long long used = 0;
    for (const auto& line : lines_) {
        const auto* dish = menu.find(line.code);
        if (dish && !dish->components.empty()) {
            used += static_cast<long long>(line.quantity) *
                std::count(dish->components.begin(), dish->components.end(), code);
        } else if (line.code == code) {
            used += line.quantity;
        }
    }
    return used;
}

int Cart::remaining(const MenuItem& item, const Menu& menu) const {
    if (item.soldOut) return 0;
    if (item.components.empty())
        return static_cast<int>(std::max(0LL, item.stock - stockUsed(item.code, menu)));
    std::map<std::string, int> required;
    for (const auto& code : item.components) ++required[code];
    int available = item.stock;
    for (const auto& pair : required) {
        const auto* dish = menu.find(pair.first);
        if (!dish || dish->soldOut) return 0;
        available = std::min(available, static_cast<int>(
            std::max(0LL, dish->stock - stockUsed(dish->code, menu)) / pair.second));
    }
    return available;
}

void Cart::add(const MenuItem& item, int quantity, const std::string& note, const Menu* menu) {
    if (item.soldOut) throw std::invalid_argument(item.code + " " + item.name + " is sold out");
    if (quantity < 1 || quantity > kMaxQuantity)
        throw std::invalid_argument("Quantity must be 1.." + std::to_string(kMaxQuantity));

    long long available = item.stock;
    if (menu) available = remaining(item, *menu);
    else for (const auto& line : lines_)
        if (line.code == item.code) available -= line.quantity;
    if (quantity > available)
        throw std::invalid_argument("Insufficient stock for " + item.code + " (remaining " +
                                    std::to_string(std::max(0LL, available)) + ")");

    for (std::size_t i = 0; i < lines_.size(); ++i) {
        CartLine& line = lines_[i];
        if (line.code != item.code || line.note != note) continue;
        if (line.quantity + quantity > kMaxQuantity)
            throw std::invalid_argument("At most " + std::to_string(kMaxQuantity) + " of " + item.code);
        line.quantity += quantity;
        history_.push_back(Step{i, quantity, false});
        return;
    }
    lines_.push_back(CartLine{item.code, item.name, item.price, quantity, note, item.category});
    history_.push_back(Step{lines_.size() - 1, quantity, true});
}

bool Cart::undo() {
    if (history_.empty()) return false;
    const Step step = history_.back();
    history_.pop_back();
    if (step.created) {
        // Steps are undone newest first, so a line created by this step is the last line.
        lines_.pop_back();
    } else {
        lines_[step.line].quantity -= step.quantity;
    }
    return true;
}

void Cart::clear() {
    lines_.clear();
    history_.clear();
}

int Cart::total() const {
    int sum = 0;
    for (const CartLine& line : lines_) sum += line.subtotal();
    return sum;
}

int Cart::itemCount() const {
    int count = 0;
    for (const CartLine& line : lines_) count += line.quantity;
    return count;
}
