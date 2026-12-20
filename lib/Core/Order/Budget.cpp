#include "Order/Budget.h"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

bool hasTag(const MenuItem& item, const std::string& tag) {
    return std::find(item.tags.begin(), item.tags.end(), tag) != item.tags.end();
}

/// The best meal found for one person at one exact price.
struct Meal {
    bool found = false;
    int categories = 0;
    int value = 0;
    std::vector<const MenuItem*> items;
};

/// One way to start a meal: nothing, or one deal and the categories it covers.
struct Start {
    const MenuItem* deal = nullptr;
    std::set<std::string> covered;
    int value = 0;
};

/// The best way found so far to spend exactly some amount in the dish table.
struct DishState {
    bool reachable = false;
    int categories = 0;
    std::size_t parent = 0;  ///< Spend before the last category was decided.
    int choice = -1;         ///< Item index picked in that category, or -1 for none.
};

/// The best way found so far to feed the first people for exactly some amount.
struct GroupState {
    bool reachable = false;
    int categories = 0;
    int value = 0;
    std::size_t parent = 0;  ///< Spend before the last person's meal.
};

bool better(int categories, int value, int bestCategories, int bestValue) {
    return categories != bestCategories ? categories > bestCategories : value > bestValue;
}

/// Fills best[c] with the best meal costing exactly c that begins with @p start.
void addMeals(const Menu& menu, const std::vector<std::vector<int>>& groups, const Start& start,
              std::vector<Meal>& best) {
    const auto& items = menu.items();
    const int startPrice = start.deal ? start.deal->price : 0;
    if (startPrice >= static_cast<int>(best.size())) return;
    std::vector<const std::vector<int>*> open;  // Categories the deal does not cover.
    for (const auto& group : groups)
        if (!start.covered.count(items[group.front()].category)) open.push_back(&group);

    // table[g][s]: most categories from the first g open groups for exactly s dollars.
    const std::size_t width = best.size() - static_cast<std::size_t>(startPrice);
    std::vector<std::vector<DishState>> table(open.size() + 1, std::vector<DishState>(width));
    table[0][0].reachable = true;
    for (std::size_t g = 0; g < open.size(); ++g) {
        for (std::size_t spent = 0; spent < width; ++spent) {
            const DishState& from = table[g][spent];
            if (!from.reachable) continue;
            auto offer = [&](std::size_t to, int categories, int choice) {
                DishState& target = table[g + 1][to];
                if (!target.reachable || categories > target.categories)
                    target = DishState{true, categories, spent, choice};
            };
            offer(spent, from.categories, -1);  // Skip this category.
            for (int index : *open[g]) {        // Or take one dish from it.
                const std::size_t to = spent + static_cast<std::size_t>(items[index].price);
                if (to < width) offer(to, from.categories + 1, index);
            }
        }
    }

    for (std::size_t spent = 0; spent < width; ++spent) {
        const DishState& end = table.back()[spent];
        if (!end.reachable) continue;
        const int categories = static_cast<int>(start.covered.size()) + end.categories;
        const int value = start.value + static_cast<int>(spent);
        Meal& slot = best[static_cast<std::size_t>(startPrice) + spent];
        if (categories == 0 || (slot.found && !better(categories, value, slot.categories, slot.value)))
            continue;
        Meal meal{true, categories, value, {}};
        if (start.deal) meal.items.push_back(start.deal);
        std::vector<const MenuItem*> dishes;
        std::size_t at = spent;
        for (std::size_t g = open.size(); g > 0; --g) {
            const DishState& state = table[g][at];
            if (state.choice >= 0) dishes.push_back(&items[state.choice]);
            at = state.parent;
        }
        meal.items.insert(meal.items.end(), dishes.rbegin(), dishes.rend());
        slot = std::move(meal);
    }
}

}  // namespace

std::string BudgetPick::orderCode() const {
    std::vector<std::pair<std::string, int>> counts;  // In order of first appearance.
    for (const MenuItem* item : items) {
        auto found = std::find_if(counts.begin(), counts.end(),
                                  [item](const auto& count) { return count.first == item->code; });
        if (found == counts.end()) counts.emplace_back(item->code, 1);
        else ++found->second;
    }
    std::string code;
    for (const auto& [itemCode, count] : counts) {
        code += (code.empty() ? "" : " ") + itemCode;
        if (count > 1) code += "x" + std::to_string(count);
    }
    return code;
}

bool allowedByFilter(const MenuItem& item, const BudgetFilter& filter) {
    if (item.soldOut || item.stock == 0) return false;
    if (filter.vegetarianOnly && !hasTag(item, "veg")) return false;
    if (filter.noSpicy && hasTag(item, "hot")) return false;
    return true;
}

std::optional<BudgetPick> recommendWithinBudget(const Menu& menu, int budget, const BudgetFilter& filter,
                                                const std::vector<Deal>& deals, int people) {
    if (budget < 0 || budget > kMaxBudget)
        throw std::invalid_argument("Enter a budget from $0 to $" + std::to_string(kMaxBudget) + ".");
    if (people < 1 || people > kMaxPeople)
        throw std::invalid_argument("Choose 1 to " + std::to_string(kMaxPeople) + " people.");
    const auto& items = menu.items();
    std::set<std::string> dealCodes;
    for (const auto& deal : deals) dealCodes.insert(normalizeItemCode(deal.code));

    // Group the allowed dishes by category: one group per category. Deals are
    // left out here; they come in below, as ways to start a meal.
    std::vector<std::vector<int>> groups;
    for (const auto& category : menu.categories()) {
        std::vector<int> group;
        for (std::size_t i = 0; i < items.size(); ++i)
            if (items[i].category == category && category != kSetMealCategory &&
                !dealCodes.count(items[i].code) &&
                allowedByFilter(items[i], filter))
                group.push_back(static_cast<int>(i));
        if (!group.empty()) groups.push_back(group);
    }

    // Ways to start a meal: no deal, or each deal that is on the menu and allowed.
    std::vector<Start> starts(1);
    for (const auto& deal : deals) {
        const MenuItem* set = menu.find(deal.code);
        if (!set || !allowedByFilter(*set, filter)) continue;
        Start start{set, {}, dealValue(deal, menu)};
        for (const auto& code : deal.items)
            if (const MenuItem* dish = menu.find(code)) start.covered.insert(dish->category);
        starts.push_back(std::move(start));
    }

    // Step 1: the best meal for one person at every exact price.
    const std::size_t width = static_cast<std::size_t>(budget) + 1;
    std::vector<Meal> meals(width);
    for (const auto& start : starts) addMeals(menu, groups, start, meals);
    std::vector<std::size_t> prices;  // Prices that buy a meal.
    for (std::size_t price = 0; price < width; ++price)
        if (meals[price].found) prices.push_back(price);

    // Step 2: table[p][s]: the best meals for p people costing exactly s dollars.
    std::vector<std::vector<GroupState>> table(static_cast<std::size_t>(people) + 1,
                                               std::vector<GroupState>(width));
    table[0][0].reachable = true;
    for (std::size_t p = 0; p < static_cast<std::size_t>(people); ++p) {
        for (std::size_t spent = 0; spent < width; ++spent) {
            const GroupState& from = table[p][spent];
            if (!from.reachable) continue;
            for (std::size_t price : prices) {
                const std::size_t to = spent + price;
                if (to >= width) break;
                const int categories = from.categories + meals[price].categories;
                const int value = from.value + meals[price].value;
                GroupState& target = table[p + 1][to];
                if (!target.reachable || better(categories, value, target.categories, target.value))
                    target = GroupState{true, categories, value, spent};
            }
        }
    }

    // Best end state: most categories, then most value, then the lowest price.
    const auto& last = table.back();
    std::optional<std::size_t> best;
    for (std::size_t spent = 0; spent < width; ++spent)
        if (last[spent].reachable &&
            (!best || better(last[spent].categories, last[spent].value, last[*best].categories,
                             last[*best].value)))
            best = spent;
    if (!best) return std::nullopt;

    // Walk back through the table to give each person a meal.
    BudgetPick pick;
    pick.total = static_cast<int>(*best);
    pick.value = last[*best].value;
    std::size_t spent = *best;
    for (std::size_t p = static_cast<std::size_t>(people); p > 0; --p) {
        const std::size_t before = table[p][spent].parent;
        pick.meals.push_back(meals[spent - before].items);
        spent = before;
    }
    std::reverse(pick.meals.begin(), pick.meals.end());
    for (const auto& meal : pick.meals) pick.items.insert(pick.items.end(), meal.begin(), meal.end());
    return pick;
}
