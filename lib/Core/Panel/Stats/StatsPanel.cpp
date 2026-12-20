#include "Panel/Stats/StatsPanel.h"
#include "Panel/Component/Terminal.h"
#include "Util/TextWidth.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace {

constexpr char kFullBlock[] = "\xE2\x96\x88";
constexpr char kLightShade[] = "\xE2\x96\x91";

std::string formatAverage(double value) {
    const long long tenths = std::llround(value * 10.0);
    return "$" + std::to_string(tenths / 10) + "." + std::to_string(std::abs(tenths % 10));
}

std::string renderBar(int value, int maxValue, int barWidth, bool color,
                      ui::Style fillStyle = ui::Style::Success) {
    int filled = 0;
    if (maxValue > 0 && value > 0) {
        filled = static_cast<int>(std::lround(
            static_cast<double>(value) * static_cast<double>(barWidth) /
            static_cast<double>(maxValue)));
        if (filled == 0) filled = 1;
        if (filled > barWidth) filled = barWidth;
    }
    std::string filledStr;
    for (int i = 0; i < filled; ++i) filledStr += kFullBlock;
    std::string emptyStr;
    for (int i = filled; i < barWidth; ++i) emptyStr += kLightShade;

    return ui::styled(filledStr, fillStyle, color) +
           ui::styled(emptyStr, ui::Style::Dim, color);
}

}  // namespace

SalesStatsView::SalesStatsView(const OrderHistory& history, bool color)
    : history_(history), color_(color) {}

SalesSummary SalesStatsView::currentSummary() const {
    return analytics::analyzeSales(history_.all(), filterRestaurantId_);
}

void SalesStatsView::render(std::ostream& out) const {
    const SalesSummary summary = currentSummary();
    ui::rule(out, ui::Rule::Middle);

    std::string scope = "Scope: All restaurants";
    if (filterRestaurantId_) {
        scope = "Scope: Restaurant #" + std::to_string(*filterRestaurantId_);
        if (!summary.filterRestaurantName.empty()) {
            scope += " (" + summary.filterRestaurantName + ")";
        }
    }
    ui::row(out, ui::styled(ui::clip(scope, ui::kContentWidth), ui::Style::Bold, color_));

    if (summary.totalOrders == 0) {
        ui::row(out, ui::styled("No sales data available for this selection yet.",
                                ui::Style::Dim, color_));
        ui::rule(out, ui::Rule::Bottom);
        return;
    }

    const std::string kpi =
        "Orders: " + std::to_string(summary.totalOrders) + ui::kDot +
        "Items sold: " + std::to_string(summary.totalItemsSold) + ui::kDot +
        "Revenue: " + ui::formatPrice(summary.totalRevenue) + ui::kDot +
        "Avg order: " + formatAverage(summary.averageOrderValue);
    ui::row(out, ui::styled(ui::clip(kpi, ui::kContentWidth), ui::Style::Success, color_));

    if (summary.couponOrders > 0) {
        const std::string couponLine =
            "Coupons used: " + std::to_string(summary.couponOrders) +
            (summary.couponOrders == 1 ? " order" : " orders") + ui::kDot +
            "Total saved: " + ui::formatPrice(summary.totalDiscount);
        ui::row(out, ui::styled(ui::clip(couponLine, ui::kContentWidth), ui::Style::Warning, color_));
    }

    ui::rule(out, ui::Rule::Middle);
    ui::row(out, ui::styled("Top Selling Dishes", ui::Style::Bold, color_));
    const int maxQty = summary.topItems.empty() ? 0 : summary.topItems.front().quantitySold;
    const std::size_t itemLimit = std::min<std::size_t>(summary.topItems.size(), 5);
    for (std::size_t i = 0; i < itemLimit; ++i) {
        const auto& item = summary.topItems[i];
        const std::string rank = text::padRight(std::to_string(i + 1) + ".", 3);
        const std::string code = text::padRight(ui::clip(item.code, 4), 4);
        const std::string name = text::padRight(ui::clip(item.name, 24), 24);
        const std::string bar = renderBar(item.quantitySold, maxQty, 20, color_);
        const std::string qty = text::padLeft(std::to_string(item.quantitySold) + " sold", 8);
        const std::string rev = text::padLeft(ui::formatPrice(item.revenue), 10);
        ui::row(out, rank + ui::styled(code, ui::Style::Bold, color_) + " " +
                         name + "  " + bar + "  " + qty + "  " + rev);
    }

    if (!filterRestaurantId_ && !summary.topRestaurants.empty()) {
        ui::rule(out, ui::Rule::Middle);
        ui::row(out, ui::styled("Top Restaurants by Revenue", ui::Style::Bold, color_));
        const std::size_t restLimit = std::min<std::size_t>(summary.topRestaurants.size(), 4);
        for (std::size_t i = 0; i < restLimit; ++i) {
            const auto& rest = summary.topRestaurants[i];
            const std::string prefix = text::padRight(
                std::to_string(i + 1) + ". #" + std::to_string(rest.restaurantId), 9);
            const std::string name = text::padRight(ui::clip(rest.restaurantName, 34), 34);
            const std::string orders = text::padLeft(
                std::to_string(rest.orderCount) + (rest.orderCount == 1 ? " order" : " orders"), 10);
            const std::string items = text::padLeft(
                std::to_string(rest.itemsSold) + (rest.itemsSold == 1 ? " item" : " items"), 9);
            const std::string rev = text::padLeft(ui::formatPrice(rest.revenue), 8);
            ui::row(out, prefix + name + "  " + orders + "  " + items + "  " +
                             ui::styled(rev, ui::Style::Success, color_));
        }
    }

    if (summary.hasTimestampData) {
        int maxBucketOrders = 0;
        for (const auto& b : summary.timeBuckets) {
            if (b.orderCount > maxBucketOrders) maxBucketOrders = b.orderCount;
        }
        if (maxBucketOrders > 0) {
            ui::rule(out, ui::Rule::Middle);
            ui::row(out, ui::styled("Peak Hours (Orders by Meal Period)", ui::Style::Bold, color_));
            for (const auto& b : summary.timeBuckets) {
                const std::string label = text::padRight(b.label, 17);
                const std::string bar = renderBar(b.orderCount, maxBucketOrders, 24, color_,
                                                  ui::Style::Warning);
                const std::string cnt = text::padLeft(
                    std::to_string(b.orderCount) + (b.orderCount == 1 ? " order" : " orders"), 10);
                const std::string rev = text::padLeft(ui::formatPrice(b.revenue), 9);
                ui::row(out, label + "  " + bar + "  " + cnt + "  " + rev);
            }
        }
    }

    if (!summary.topNotes.empty()) {
        ui::rule(out, ui::Rule::Middle);
        std::string notesLine = "Popular notes: ";
        const std::size_t noteLimit = std::min<std::size_t>(summary.topNotes.size(), 3);
        for (std::size_t i = 0; i < noteLimit; ++i) {
            if (i > 0) notesLine += ui::kDot;
            notesLine += "\"" + summary.topNotes[i].note + "\" (" +
                         std::to_string(summary.topNotes[i].count) + ")";
        }
        ui::row(out, ui::styled(ui::clip(notesLine, ui::kContentWidth), ui::Style::Dim, color_));
    }

    ui::rule(out, ui::Rule::Bottom);
}
