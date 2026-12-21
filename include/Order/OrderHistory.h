/**
 * @file OrderHistory.h
 * @brief OrderRecord, OrderHistory and 6-character order ID formatting.
 */
#ifndef FOODPANDA_ORDER_ORDERHISTORY_H
#define FOODPANDA_ORDER_ORDERHISTORY_H

#include "Order/Cart.h"
#include "Restaurant/Restaurant.h"

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

/**
 * @brief A completed order kept for the session's history screen and CSV journal.
 */
struct OrderRecord {
    int number = 0;                 ///< Sequential order number starting from 1.
    std::string code;               ///< Restaurant ID + 1 letter + 2 digits, e.g. 101A01.
    Restaurant restaurant{0, "", 0, 0};
    std::vector<CartLine> lines;
    int total = 0;
    int deliveryFee = 0;
    std::string timestamp{};          ///< Local time formatted as YYYY-MM-DD HH:MM:SS (optional).
    std::string couponCode{};         ///< Applied coupon code, if any.
    int discount = 0;               ///< Total discount applied in dollars.
    int roseFee = 0;
    std::string note{};               ///< Optional order-level note.

    /// @return Total number of portions across all lines in this order.
    int itemCount() const;
};

/**
 * @brief Formats an order code as restaurant ID + 1 uppercase letter + 2 digits.
 *
 * Maps orderNumber 1..99 to A01..A99, 100..198 to B01..B99, etc.
 * @throws std::invalid_argument if @p orderNumber < 1.
 */
std::string makeOrderCode(int restaurantId, int orderNumber);

/**
 * @brief Stores completed orders for the kiosk session and loaded CSV journal.
 */
class OrderHistory {
public:
    /// @brief Appends a completed order record.
    void add(OrderRecord record);

    bool empty() const { return records_.empty(); }
    std::size_t size() const { return records_.size(); }

    /// @return All records stored oldest first.
    const std::vector<OrderRecord>& all() const { return records_; }

    /// @return Records ordered newest first.
    std::vector<OrderRecord> newestFirst() const;

    /// @return The most recently placed order (precondition: !empty()).
    const OrderRecord& newest() const;

    /// @brief Finds an order by its code, matching ASCII letters ignoring case.
    const OrderRecord* findByCode(std::string_view code) const;

    /// @brief Finds the most recent order placed at the given restaurant ID.
    const OrderRecord* findLatestByRestaurantId(int restaurantId) const;

private:
    std::vector<OrderRecord> records_;  ///< Stored oldest first.
};

#endif
