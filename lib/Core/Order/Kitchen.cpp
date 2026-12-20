#include "Order/Kitchen.h"

#include <algorithm>
#include <chrono>
#include <utility>

namespace {

long long minutesSinceStart() {
    using namespace std::chrono;
    static const auto start = steady_clock::now();
    return duration_cast<minutes>(steady_clock::now() - start).count();
}

}  // namespace

int prepMinutes(const std::vector<CartLine>& lines) {
    int portions = 0;
    for (const auto& line : lines) portions += line.quantity;
    return kBaseMinutes + kMinutesPerPortion * portions;
}

KitchenQueue::KitchenQueue() : KitchenQueue(minutesSinceStart) {}

KitchenQueue::KitchenQueue(Clock now) : now_(std::move(now)) {}

KitchenTicket KitchenQueue::enqueue(const std::vector<CartLine>& lines) {
    const long long now = now_();
    KitchenTicket ticket;
    ticket.ordersAhead = waiting();
    // The kitchen is free now, or when the last order in the queue is ready.
    const long long start = readyAt_.empty() ? now : std::max(now, readyAt_.back());
    const long long ready = start + prepMinutes(lines);
    readyAt_.push_back(ready);
    ticket.waitMinutes = static_cast<int>(ready - now);
    return ticket;
}

int KitchenQueue::waiting() const {
    const long long now = now_();
    return static_cast<int>(std::count_if(readyAt_.begin(), readyAt_.end(),
                                          [now](long long ready) { return ready > now; }));
}
