/**
 * @file OrderStorage.h
 * @brief CSV persistence for completed order journals, draft carts, and demo seeding.
 */
#ifndef FOODPANDA_ORDER_ORDERSTORAGE_H
#define FOODPANDA_ORDER_ORDERSTORAGE_H

#include "Order/Cart.h"
#include "Order/OrderHistory.h"

#include <optional>
#include <string>
#include <vector>

/**
 * @brief Result of loading orders from an order journal CSV.
 */
struct OrderLoadResult {
    std::vector<OrderRecord> orders;
    int skippedLines = 0;  ///< Malformed or truncated rows skipped during recovery.
};

/**
 * @brief Snapshot of an unfinished cart saved to CSV so ordering can resume later.
 */
struct DraftCartSnapshot {
    int restaurantId = 0;
    std::string restaurantName;
    std::vector<CartLine> items;

    int itemCount() const;
    int total() const;
};

namespace storage {

/// @return Current local time formatted as YYYY-MM-DD HH:MM:SS.
std::string currentTimestamp();

/**
 * @brief Appends a completed order to @p path, creating the file and header if needed.
 * Uses record.timestamp if non-empty, otherwise stamps with currentTimestamp().
 * @throws std::runtime_error if the file cannot be written.
 */
void appendOrder(const std::string& path, const OrderRecord& record);

/**
 * @brief Loads completed orders from @p path, skipping malformed lines safely.
 * Returns an empty result if @p path does not exist.
 */
OrderLoadResult loadOrders(const std::string& path);

/**
 * @return One past the highest order number in @p orders, or 1 if empty.
 */
int nextOrderNumber(const std::vector<OrderRecord>& orders);

/**
 * @brief Writes a curated set of multi-restaurant, multi-hour demo orders to @p path.
 * @return Number of demo orders written.
 * @throws std::runtime_error if the file cannot be written.
 */
int seedDemoOrders(const std::string& path);

/**
 * @brief Saves an unfinished cart snapshot to @p path (or removes @p path if empty).
 * Uses a temporary file and rename so a crash mid-write does not corrupt the draft.
 * @throws std::runtime_error if the file cannot be written.
 */
void saveDraft(const std::string& path, const DraftCartSnapshot& draft);

/**
 * @brief Loads a saved draft cart from @p path, or std::nullopt if missing/empty/invalid.
 */
std::optional<DraftCartSnapshot> loadDraft(const std::string& path);

/**
 * @brief Removes the draft cart file at @p path if it exists.
 */
void clearDraft(const std::string& path);

}  // namespace storage

#endif
