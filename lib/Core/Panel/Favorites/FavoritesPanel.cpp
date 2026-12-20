#include "Panel/Favorites/FavoritesPanel.h"
#include "Panel/Component/Terminal.h"
#include "Util/TextWidth.h"

#include <algorithm>
#include <string>

FavoritesView::FavoritesView(const OrderHistory& history, bool color)
    : history_(history), color_(color) {}

std::vector<ItemSalesStat> FavoritesView::topFavorites() const {
    const SalesSummary summary = analytics::analyzeSales(history_.all());
    std::vector<ItemSalesStat> result;
    const std::size_t limit = std::min<std::size_t>(summary.topItems.size(), 5);
    result.reserve(limit);
    for (std::size_t i = 0; i < limit; ++i) {
        result.push_back(summary.topItems[i]);
    }
    return result;
}

void FavoritesView::render(std::ostream& out) const {
    ui::rule(out, ui::Rule::Middle);
    const auto favs = topFavorites();
    if (favs.empty()) {
        ui::row(out, ui::styled("No order history yet. Place an order to build your favorites!",
                                ui::Style::Dim, color_));
        ui::rule(out, ui::Rule::Bottom);
        return;
    }

    ui::row(out, ui::styled("Your Most-Ordered Dishes (Type 1-" + std::to_string(favs.size()) +
                                " to quick-order)",
                            ui::Style::Bold, color_));
    ui::rule(out, ui::Rule::Middle);

    for (std::size_t i = 0; i < favs.size(); ++i) {
        const auto& item = favs[i];
        const std::string rank = text::padRight("[" + std::to_string(i + 1) + "]", 4);
        const std::string rest = text::padRight("#" + std::to_string(item.restaurantId), 5);
        const std::string code = text::padRight(ui::clip(item.code, 4), 5);
        const std::string name = text::padRight(ui::clip(item.name, 34), 35);
        const std::string count = text::padLeft(std::to_string(item.quantitySold) + "x ordered", 12);
        const int avgPrice = item.quantitySold > 0 ? item.revenue / item.quantitySold : 0;
        const std::string price = text::padLeft(ui::formatPrice(avgPrice), 9);
        ui::row(out, ui::styled(rank, ui::Style::Success, color_) + " " +
                         ui::styled(rest, ui::Style::Dim, color_) + " " +
                         ui::styled(code, ui::Style::Bold, color_) +
                         name + " " + count + " " + price);
    }

    if (!history_.empty()) {
        ui::rule(out, ui::Rule::Middle);
        const auto& latest = history_.newest();
        const std::string lastLine = "Latest order: " + latest.code + " at #" +
                                     std::to_string(latest.restaurant.id) + " " +
                                     latest.restaurant.name + " (" +
                                     std::to_string(latest.itemCount()) + " items, " +
                                     ui::formatPrice(latest.total) + ") - type last";
        ui::row(out, ui::styled(ui::clip(lastLine, ui::kContentWidth), ui::Style::Dim, color_));
    }

    ui::rule(out, ui::Rule::Bottom);
}
