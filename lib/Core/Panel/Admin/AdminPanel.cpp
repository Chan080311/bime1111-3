#include "Panel/Admin/AdminPanel.h"
#include "Panel/Component/Terminal.h"
#include "Util/TextWidth.h"

#include <algorithm>
#include <string>

AdminView::AdminView(const RestaurantData& data, const AdminState& state, bool color)
    : data_(data), state_(state), color_(color) {}

void AdminView::render(std::ostream& out) const {
    ui::rule(out, ui::Rule::Middle);

    if (!state_.unlocked) {
        ui::row(out, ui::styled("Merchant Admin Mode (Locked)", ui::Style::Warning, color_));
        ui::row(out, "Enter the 4-digit merchant PIN to edit dish prices and stock status.");
        ui::row(out, ui::styled("Hint: Default demo PIN is 1234. Type b to cancel.",
                                ui::Style::Dim, color_));
        ui::rule(out, ui::Rule::Bottom);
        return;
    }

    if (!state_.restaurant) {
        ui::row(out, ui::styled("Merchant Admin Mode (Unlocked) - Select a Restaurant",
                                ui::Style::Success, color_));
        ui::rule(out, ui::Rule::Middle);
        const auto restaurants = data_.getFilteredAndSorted();
        const std::size_t limit = std::min<std::size_t>(restaurants.size(), 15);
        for (std::size_t i = 0; i < limit; ++i) {
            const auto& r = restaurants[i];
            const std::string idCol = text::padRight("#" + std::to_string(r.id), 6);
            const std::string nameCol = text::padRight(ui::clip(r.name, 44), 44);
            const std::string feeCol = text::padLeft("Fee " + ui::formatPrice(r.deliveryFee), 10);
            const std::string rateCol = text::padLeft(ui::formatRating(r.rating) + " star", 12);
            ui::row(out, ui::styled(idCol, ui::Style::Bold, color_) + nameCol + "  " +
                             feeCol + "  " + rateCol);
        }
        ui::rule(out, ui::Rule::Bottom);
        return;
    }

    const auto& r = *state_.restaurant;
    const std::string header = "Editing #" + std::to_string(r.id) + " " + r.name +
                               "  (saves directly to CSV)";
    ui::row(out, ui::styled(ui::clip(header, ui::kContentWidth), ui::Style::Success, color_));
    ui::rule(out, ui::Rule::Middle);

    if (state_.menu.empty()) {
        ui::row(out, ui::styled("This restaurant has no menu items yet.", ui::Style::Dim, color_));
        ui::rule(out, ui::Rule::Bottom);
        return;
    }

    ui::row(out, ui::styled(text::padRight("Code", 6) + text::padRight("Dish", 42) +
                                text::padLeft("Price", 10) + "  " + text::padLeft("Stock", 8) + "  " + text::padLeft("Status", 12),
                            ui::Style::Bold, color_));
    for (const auto& item : state_.menu.items()) {
        const std::string codeCol = text::padRight(ui::clip(item.code, 5), 6);
        const std::string nameCol = text::padRight(ui::clip(item.name, 40), 42);
        const std::string priceCol = text::padLeft(ui::formatPrice(item.price), 10);
        const std::string statusText = (item.soldOut || item.stock == 0) ? "SOLD OUT" : "IN STOCK";
        const std::string statusCol = text::padLeft(statusText, 12);
        const ui::Style statusStyle = (item.soldOut || item.stock == 0) ? ui::Style::Error : ui::Style::Success;
        ui::row(out, ui::styled(codeCol, ui::Style::Bold, color_) + nameCol +
                         priceCol + "  " + text::padLeft(std::to_string(item.stock), 8) + "  " + ui::styled(statusCol, statusStyle, color_));
    }
    ui::rule(out, ui::Rule::Bottom);
}
