#include "Menu/Deal.h"
#include "Util/Csv.h"

#include <algorithm>
#include <fstream>
#include <map>
#include <stdexcept>

namespace {

bool hasTag(const MenuItem& item, const std::string& tag) {
    return std::find(item.tags.begin(), item.tags.end(), tag) != item.tags.end();
}

std::vector<std::string> splitCodes(const std::string& field) {
    std::vector<std::string> codes;
    std::string code;
    for (char c : field + "+") {
        if (c != '+') {
            code += c;
        } else if (!code.empty()) {
            if (!isItemCode(code)) throw std::runtime_error("invalid dish code '" + code + "'");
            codes.push_back(normalizeItemCode(code));
            code.clear();
        }
    }
    if (codes.size() < 2) throw std::runtime_error("a deal needs at least 2 dishes");
    return codes;
}

}  // namespace

std::string dealPathFor(int restaurantId, const std::string& directory) {
    return directory + "/" + std::to_string(restaurantId) + ".csv";
}

std::vector<Deal> getDealsOrEmpty(const std::string& path) {
    std::ifstream file(path);
    if (!file) return {};
    std::vector<Deal> deals;
    std::string line;
    std::getline(file, line);  // header
    int lineNumber = 1;
    while (std::getline(file, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        try {
            const auto fields = csv::splitLine(line);
            if (fields.size() != 4) throw std::runtime_error("expected 4 fields, got " + std::to_string(fields.size()));
            if (!isItemCode(fields[0])) throw std::runtime_error("invalid deal code '" + fields[0] + "'");
            if (fields[1].empty()) throw std::runtime_error("a deal needs a name");
            Deal deal{normalizeItemCode(fields[0]), fields[1], splitCodes(fields[2]),
                      csv::parseInt(fields[3], "price")};
            if (deal.price < 0) throw std::runtime_error("price must be $0 or more");
            deals.push_back(std::move(deal));
        } catch (const std::exception& e) {
            throw std::runtime_error(path + ":" + std::to_string(lineNumber) + ": " + e.what());
        }
    }
    return deals;
}

int dealValue(const Deal& deal, const Menu& menu) {
    int value = 0;
    for (const auto& code : deal.items)
        if (const MenuItem* item = menu.find(code)) value += item->price;
    return value;
}

Menu withDeals(const Menu& menu, const std::vector<Deal>& deals) {
    if (deals.empty() || menu.empty()) return menu;
    std::vector<MenuItem> items = menu.items();
    for (const auto& deal : deals) {
        if (menu.find(deal.code)) continue;
        MenuItem set{deal.code, kSetMealCategory, deal.name + " (", deal.price, false, {}};
        bool known = true, allVeg = true, anyHot = false;

        set.stock = MenuItem::kMaxStock;
        std::map<std::string, int> required;
        for (std::size_t i = 0; i < deal.items.size() && known; ++i) {
            const MenuItem* dish = menu.find(deal.items[i]);
            if (!dish) {
                known = false;
                break;
            }
            set.name += (i ? "+" : "") + dish->code;
            set.components.push_back(dish->code);
            set.soldOut = set.soldOut || dish->soldOut || dish->stock == 0;
            set.stock = std::min(set.stock, dish->stock / ++required[dish->code]);
            allVeg = allVeg && hasTag(*dish, "veg");
            anyHot = anyHot || hasTag(*dish, "hot");
        }
        if (!known) continue;
        set.name += ")";
        set.soldOut = set.soldOut || set.stock == 0;
        if (allVeg) set.tags.push_back("veg");
        if (anyHot) set.tags.push_back("hot");
        items.push_back(set);
    }
    return Menu(items);
}
