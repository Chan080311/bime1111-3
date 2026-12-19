#include "Order/OrderHistory.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <utility>

namespace {

bool equalsIgnoreCase(std::string_view left, std::string_view right) {
    if (left.size() != right.size()) return false;
    return std::equal(left.begin(), left.end(), right.begin(), [](char a, char b) {
        return std::toupper(static_cast<unsigned char>(a)) ==
               std::toupper(static_cast<unsigned char>(b));
    });
}

}  // namespace

int OrderRecord::itemCount() const {
    int count = 0;
    for (const auto& line : lines) count += line.quantity;
    return count;
}

std::string makeOrderCode(int restaurantId, int orderNumber) {
    if (orderNumber < 1) throw std::invalid_argument("Order number must be positive");
    const int zeroBased = orderNumber - 1;
    const char letter = static_cast<char>('A' + (zeroBased / 99) % 26);
    const int digits = (zeroBased % 99) + 1;
    std::string suffix(3, '0');
    suffix[0] = letter;
    suffix[1] = static_cast<char>('0' + digits / 10);
    suffix[2] = static_cast<char>('0' + digits % 10);
    return std::to_string(restaurantId) + suffix;
}

void OrderHistory::add(OrderRecord record) {
    records_.push_back(std::move(record));
}

std::vector<OrderRecord> OrderHistory::newestFirst() const {
    return {records_.rbegin(), records_.rend()};
}

const OrderRecord& OrderHistory::newest() const {
    if (records_.empty()) throw std::out_of_range("Order history is empty");
    return records_.back();
}

const OrderRecord* OrderHistory::findByCode(std::string_view code) const {
    for (auto it = records_.rbegin(); it != records_.rend(); ++it) {
        if (equalsIgnoreCase(it->code, code)) return &(*it);
    }
    return nullptr;
}

const OrderRecord* OrderHistory::findLatestByRestaurantId(int restaurantId) const {
    for (auto it = records_.rbegin(); it != records_.rend(); ++it) {
        if (it->restaurant.id == restaurantId) return &(*it);
    }
    return nullptr;
}
