/**
 * @file Kitchen.h
 * @brief KitchenQueue: pick-up numbers and estimated waiting time (final project).
 *
 * The kitchen is modelled as one cook who makes orders first come, first served:
 * - An order takes kBaseMinutes plus kMinutesPerPortion for every portion in it.
 * - A new order starts when the kitchen is free: now, or when the last order in
 *   the queue will be ready, whichever is later.
 * - Its wait is the time from now until it is ready.
 * The clock is injected, so tests can move time forward without waiting.
 */
#ifndef FOODPANDA_ORDER_KITCHEN_H
#define FOODPANDA_ORDER_KITCHEN_H

#include "Order/Cart.h"

#include <functional>
#include <vector>

/// @brief What the customer is told after checkout.
struct KitchenTicket {
    int ordersAhead = 0;  ///< Orders still being made before this one.
    int waitMinutes = 0;  ///< Estimated minutes until this order is ready.
};

/// Minutes every order takes, for setting up and packing.
constexpr int kBaseMinutes = 5;
/// Extra minutes for each portion in an order.
constexpr int kMinutesPerPortion = 2;

/// @return The minutes the kitchen needs to make @p lines.
int prepMinutes(const std::vector<CartLine>& lines);

/**
 * @brief The orders the kitchen is making, oldest first.
 */
class KitchenQueue {
public:
    /// Gives the current time in whole minutes; only differences matter.
    using Clock = std::function<long long()>;

    /// Uses the real time since the program started.
    KitchenQueue();
    /// Uses @p now as the clock (tests pass a fake one).
    explicit KitchenQueue(Clock now);

    /**
     * @brief Adds an order made of @p lines to the end of the queue.
     * @return How many orders are ahead of it and how long it will take.
     */
    KitchenTicket enqueue(const std::vector<CartLine>& lines);

    /// @return The number of orders that are not ready yet.
    int waiting() const;

private:
    Clock now_;
    std::vector<long long> readyAt_;  ///< Minute each order is ready, oldest first.
};

#endif
