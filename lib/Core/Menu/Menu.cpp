#include "Menu/Menu.h"

#include <cctype>
#include <stdexcept>

std::string normalizeItemCode(std::string_view code) {
    std::string result(code);
    for (char& c : result) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return result;
}

bool isItemCode(std::string_view code) {
    if (code.empty() || code.size() > 8) return false;
    std::size_t i = 0;
    while (i < code.size() && std::isalpha(static_cast<unsigned char>(code[i]))) ++i;
    if (i == 0 || i == code.size()) return false;
    while (i < code.size() && std::isdigit(static_cast<unsigned char>(code[i]))) ++i;
    return i == code.size();
}

Menu::Menu(const std::vector<MenuItem>& items) {
    for (const MenuItem& item : items) {
        if (!isItemCode(item.code)) throw std::invalid_argument("Bad menu code: '" + item.code + "'");
        if (item.name.empty()) throw std::invalid_argument("Empty name for menu code " + item.code);
        if (item.price < 0) throw std::invalid_argument("Negative price for menu code " + item.code);
        if (item.stock < 0 || item.stock > MenuItem::kMaxStock)
            throw std::invalid_argument("Stock must be 0..999999 for " + item.code);
        MenuItem copy = item;
        copy.code = normalizeItemCode(item.code);
        for (const MenuItem& existing : items_) {
            if (existing.code == copy.code) throw std::invalid_argument("Duplicate menu code " + copy.code);
        }
        items_.push_back(copy);
    }
}

const MenuItem* Menu::find(std::string_view code) const {
    const std::string wanted = normalizeItemCode(code);
    for (const MenuItem& item : items_) {
        if (item.code == wanted) return &item;
    }
    return nullptr;
}

std::vector<std::string> Menu::categories() const {
    std::vector<std::string> result;
    for (const MenuItem& item : items_) {
        bool seen = false;
        for (const std::string& category : result) seen = seen || category == item.category;
        if (!seen) result.push_back(item.category);
    }
    return result;
}
