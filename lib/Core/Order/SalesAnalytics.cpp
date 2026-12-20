#include "Order/SalesAnalytics.h"
#include "Util/Csv.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <unordered_map>

namespace analytics {

SalesSummary analyzeSales(const std::vector<OrderRecord>& orders,
                          std::optional<int> restaurantIdFilter) {
    SalesSummary summary;
    summary.restaurantIdFilter = restaurantIdFilter;

    std::unordered_map<std::string, ItemSalesStat> itemMap;
    std::unordered_map<int, RestaurantSalesStat> restaurantMap;
    std::unordered_map<std::string, int> noteCounts;

    for (const auto& order : orders) {
        if (restaurantIdFilter && order.restaurant.id != *restaurantIdFilter) continue;
        if (restaurantIdFilter && summary.filterRestaurantName.empty()) {
            summary.filterRestaurantName = order.restaurant.name;
        }

        ++summary.totalOrders;
        summary.totalRevenue += order.total;

        auto& restStat = restaurantMap[order.restaurant.id];
        if (restStat.restaurantId == 0) {
            restStat.restaurantId = order.restaurant.id;
            restStat.restaurantName = order.restaurant.name;
        }
        ++restStat.orderCount;
        restStat.revenue += order.total;

        for (const auto& item : order.lines) {
            summary.totalItemsSold += item.quantity;
            restStat.itemsSold += item.quantity;

            const std::string key = std::to_string(order.restaurant.id) + "|" + item.code;
            auto& stat = itemMap[key];
            if (stat.code.empty()) {
                stat.restaurantId = order.restaurant.id;
                stat.restaurantName = order.restaurant.name;
                stat.code = item.code;
                stat.name = item.name;
            }
            stat.quantitySold += item.quantity;
            stat.revenue += item.subtotal();

            if (!item.note.empty()) {
                noteCounts[item.note] += item.quantity;
            }
        }
    }

    if (summary.totalOrders > 0) {
        summary.averageOrderValue =
            static_cast<double>(summary.totalRevenue) / static_cast<double>(summary.totalOrders);
    }

    summary.topItems.reserve(itemMap.size());
    for (auto& kv : itemMap) summary.topItems.push_back(std::move(kv.second));
    std::sort(summary.topItems.begin(), summary.topItems.end(),
              [](const ItemSalesStat& a, const ItemSalesStat& b) {
                  if (a.quantitySold != b.quantitySold) return a.quantitySold > b.quantitySold;
                  if (a.revenue != b.revenue) return a.revenue > b.revenue;
                  if (a.restaurantId != b.restaurantId) return a.restaurantId < b.restaurantId;
                  return a.code < b.code;
              });

    summary.topRestaurants.reserve(restaurantMap.size());
    for (auto& kv : restaurantMap) summary.topRestaurants.push_back(std::move(kv.second));
    std::sort(summary.topRestaurants.begin(), summary.topRestaurants.end(),
              [](const RestaurantSalesStat& a, const RestaurantSalesStat& b) {
                  if (a.revenue != b.revenue) return a.revenue > b.revenue;
                  if (a.orderCount != b.orderCount) return a.orderCount > b.orderCount;
                  return a.restaurantId < b.restaurantId;
              });

    summary.topNotes.reserve(noteCounts.size());
    for (auto& kv : noteCounts) summary.topNotes.push_back(NoteStat{kv.first, kv.second});
    std::sort(summary.topNotes.begin(), summary.topNotes.end(),
              [](const NoteStat& a, const NoteStat& b) {
                  if (a.count != b.count) return a.count > b.count;
                  return a.note < b.note;
              });

    return summary;
}

void exportSalesReportCsv(const std::string& path, const SalesSummary& summary) {
    if (path.empty()) throw std::runtime_error("Sales report path is empty");

    const std::filesystem::path filePath(path);
    const auto parent = filePath.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(parent, ec);
    }

    std::ofstream out(filePath, std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("Cannot open sales report for writing: " + path);

    out << "rank,restaurant_id,restaurant_name,item_code,item_name,quantity_sold,revenue\n";
    for (std::size_t i = 0; i < summary.topItems.size(); ++i) {
        const auto& item = summary.topItems[i];
        out << csv::joinLine({
            std::to_string(i + 1),
            std::to_string(item.restaurantId),
            item.restaurantName,
            item.code,
            item.name,
            std::to_string(item.quantitySold),
            std::to_string(item.revenue),
        }) << '\n';
    }
    out.flush();
    if (!out) throw std::runtime_error("Failed writing sales report: " + path);
}

}  // namespace analytics
