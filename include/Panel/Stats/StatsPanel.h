/**
 * @file StatsPanel.h
 * @brief Terminal UI view for order journal sales analytics.
 */
#ifndef FOODPANDA_PANEL_STATS_STATSPANEL_H
#define FOODPANDA_PANEL_STATS_STATSPANEL_H

#include "Order/OrderHistory.h"
#include "Order/SalesAnalytics.h"
#include "Panel/Panel.h"

#include <optional>
#include <ostream>

/**
 * @brief Sales analytics dashboard with KPI summary, ANSI bar chart, and rankings.
 */
class SalesStatsView : public Renderable {
public:
    SalesStatsView(const OrderHistory& history, bool color);

    void setFilter(std::optional<int> restaurantId) { filterRestaurantId_ = restaurantId; }
    std::optional<int> filter() const { return filterRestaurantId_; }
    SalesSummary currentSummary() const;

    void render(std::ostream& out) const override;

private:
    const OrderHistory& history_;
    bool color_;
    std::optional<int> filterRestaurantId_;
};

#endif
