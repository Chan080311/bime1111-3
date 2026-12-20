/**
 * @file SalesAnalytics.h
 * @brief Aggregates order history records into sales statistics and CSV reports.
 */
#ifndef FOODPANDA_ORDER_SALESANALYTICS_H
#define FOODPANDA_ORDER_SALESANALYTICS_H

#include "Order/OrderHistory.h"

#include <optional>
#include <string>
#include <vector>

struct ItemSalesStat {
    int restaurantId = 0;
    std::string restaurantName;
    std::string code;
    std::string name;
    int quantitySold = 0;
    int revenue = 0;
};

struct RestaurantSalesStat {
    int restaurantId = 0;
    std::string restaurantName;
    int orderCount = 0;
    int itemsSold = 0;
    int revenue = 0;
};

struct NoteStat {
    std::string note;
    int count = 0;
};

struct SalesSummary {
    std::optional<int> restaurantIdFilter;
    std::string filterRestaurantName;
    int totalOrders = 0;
    int totalItemsSold = 0;
    int totalRevenue = 0;
    double averageOrderValue = 0.0;
    std::vector<ItemSalesStat> topItems;
    std::vector<RestaurantSalesStat> topRestaurants;
    std::vector<NoteStat> topNotes;
};

namespace analytics {

/**
 * @brief Computes sales metrics, item rankings, restaurant rankings, and popular notes.
 * @param orders Completed orders from OrderHistory (in-memory + CSV journal).
 * @param restaurantIdFilter Optional restaurant ID to restrict the report.
 */
SalesSummary analyzeSales(const std::vector<OrderRecord>& orders,
                          std::optional<int> restaurantIdFilter = std::nullopt);

/**
 * @brief Exports item sales rankings from @p summary to a CSV file at @p path.
 * @throws std::runtime_error if the file cannot be written.
 */
void exportSalesReportCsv(const std::string& path, const SalesSummary& summary);

}  // namespace analytics

#endif
