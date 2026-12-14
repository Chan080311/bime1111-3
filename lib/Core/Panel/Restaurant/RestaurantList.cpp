#include "Panel/Restaurant/RestaurantList.h"
#include "Panel/Component/Terminal.h"
#include "Util/TextWidth.h"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace {

constexpr int kIdWidth = 10;
constexpr int kFeeWidth = 11;
constexpr int kRatingWidth = 8;
constexpr int kNameWidth = ui::kContentWidth - kIdWidth - kFeeWidth - kRatingWidth - 6;

void tableRow(std::ostream& out, std::string_view id, std::string_view name, std::string_view fee,
              std::string_view rating, bool heading, bool color) {
    const ui::Style label = heading ? ui::Style::Bold : ui::Style::Plain;
    ui::row(out, ui::styled(text::padRight(id, kIdWidth) + "  " +
                           text::padRight(ui::clip(name, kNameWidth), kNameWidth), label, color) +
                     "  " + ui::styled(text::padLeft(fee, kFeeWidth), ui::Style::Bold, color) +
                     "  " + ui::styled(text::padLeft(rating, kRatingWidth),
                                       heading ? label : ui::Style::Warning, color));
}

}  // namespace

RestaurantList::RestaurantList(const RestaurantData& data, int pageSize, bool color)
    : data_(data), pageSize_(pageSize), color_(color) {
    if (pageSize < 1 || pageSize > 8) throw std::invalid_argument("Page size must be 1..8");
}

int RestaurantList::getTotalPages() const {
    const std::size_t count = data_.getFilteredAndSorted().size();
    return std::max(1, static_cast<int>((count + pageSize_ - 1) / pageSize_));
}

int RestaurantList::getCurrentPage() const { return std::min(page_, getTotalPages()); }
void RestaurantList::nextPage() { page_ = std::min(page_ + 1, getTotalPages()); }
void RestaurantList::prevPage() { page_ = std::max(1, getCurrentPage() - 1); }
void RestaurantList::firstPage() { page_ = 1; }

void RestaurantList::setPageSize(int pageSize) {
    if (pageSize < 1 || pageSize > 8) throw std::invalid_argument("Page size must be 1..8");
    pageSize_ = pageSize;
    firstPage();
}

std::vector<Restaurant> RestaurantList::getCurrentItems() const {
    const auto all = data_.getFilteredAndSorted();
    const auto first = std::min(all.size(), static_cast<std::size_t>(getCurrentPage() - 1) * pageSize_);
    const auto last = std::min(all.size(), first + pageSize_);
    return {all.begin() + first, all.begin() + last};
}

void RestaurantList::render(std::ostream& out) const {
    ui::rule(out, ui::Rule::Middle);
    tableRow(out, "ID", "Restaurant", "Delivery", "Rating", true, color_);
    const auto items = getCurrentItems();
    if (items.empty()) ui::row(out, "No matching restaurants.");
    for (const auto& restaurant : items) {
        tableRow(out, std::to_string(restaurant.id), restaurant.name,
                 restaurant.deliveryFee == 0 ? "Free" : ui::formatPrice(restaurant.deliveryFee),
                 "\xE2\x98\x85 " + ui::formatRating(restaurant.rating), false, color_);
    }
    ui::rule(out, ui::Rule::Middle);
    ui::row(out, ui::styled("Page " + std::to_string(getCurrentPage()) + " / " +
                            std::to_string(getTotalPages()), ui::Style::Dim, color_));
    ui::rule(out, ui::Rule::Bottom);
}
