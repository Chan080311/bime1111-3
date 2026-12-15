#include "Order/Budget.h"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace {

bool hasTag(const MenuItem& item, const std::string& tag) {
    return std::find(item.tags.begin(), item.tags.end(), tag) != item.tags.end();
}

/// The best way found so far to spend exactly some amount of money.
struct State {
    bool reachable = false;
    int categories = 0;      ///< How many categories the set covers.
    std::size_t parent = 0;  ///< Spend before the last category was decided.
    int choice = -1;         ///< Item index picked in that category, or -1 for none.
};

}  // namespace

std::string BudgetPick::orderCode() const {
    std::string code;
    for (const MenuItem* item : items) code += (code.empty() ? "" : " ") + item->code;
    return code;
}

bool allowedByFilter(const MenuItem& item, const BudgetFilter& filter) {
    if (item.soldOut) return false;
    if (filter.vegetarianOnly && !hasTag(item, "veg")) return false;
    if (filter.noSpicy && hasTag(item, "hot")) return false;
    return true;
}

std::optional<BudgetPick> recommendWithinBudget(const Menu& menu, int budget,
                                                const BudgetFilter& filter) {
    if (budget < 0 || budget > kMaxBudget)
        throw std::invalid_argument("Enter a budget from $0 to $" + std::to_string(kMaxBudget) + ".");
    const auto& items = menu.items();

    // Group the allowed dishes by category: one group per category.
    std::vector<std::vector<int>> groups;
    for (const auto& category : menu.categories()) {
        std::vector<int> group;
        for (std::size_t i = 0; i < items.size(); ++i)
            if (items[i].category == category && allowedByFilter(items[i], filter))
                group.push_back(static_cast<int>(i));
        if (!group.empty()) groups.push_back(group);
    }

    // table[g][s]: best set using the first g groups that costs exactly s dollars.
    const std::size_t width = static_cast<std::size_t>(budget) + 1;
    std::vector<std::vector<State>> table(groups.size() + 1, std::vector<State>(width));
    table[0][0].reachable = true;
    for (std::size_t g = 0; g < groups.size(); ++g) {
        for (std::size_t spent = 0; spent < width; ++spent) {
            const State& from = table[g][spent];
            if (!from.reachable) continue;
            auto offer = [&](std::size_t to, int categories, int choice) {
                State& target = table[g + 1][to];
                if (!target.reachable || categories > target.categories)
                    target = State{true, categories, spent, choice};
            };
            offer(spent, from.categories, -1);  // Skip this category.
            for (int index : groups[g]) {        // Or take one dish from it.
                const std::size_t to = spent + static_cast<std::size_t>(items[index].price);
                if (to < width) offer(to, from.categories + 1, index);
            }
        }
    }

    // Best end state: most categories, then the most money spent.
    const auto& last = table.back();
    std::size_t best = 0;
    for (std::size_t spent = 1; spent < width; ++spent)
        if (last[spent].reachable && last[spent].categories >= last[best].categories)
            best = spent;
    if (last[best].categories == 0) return std::nullopt;

    // Walk back through the table to list the chosen dishes.
    BudgetPick pick;
    pick.total = static_cast<int>(best);
    std::size_t spent = best;
    for (std::size_t g = groups.size(); g > 0; --g) {
        const State& state = table[g][spent];
        if (state.choice >= 0) pick.items.push_back(&items[state.choice]);
        spent = state.parent;
    }
    std::reverse(pick.items.begin(), pick.items.end());
    return pick;
}
