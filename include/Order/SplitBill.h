#ifndef FOODPANDA_ORDER_SPLITBILL_H
#define FOODPANDA_ORDER_SPLITBILL_H

/// The largest group a bill can be split between.
inline constexpr int kMaxSplitPeople = 20;

/// A bill in whole dollars shared as evenly as possible. The shares add up to the total.
struct SplitBill {
    int share = 0;       ///< What each person pays before the remainder.
    int payingMore = 0;  ///< How many people pay $1 more than share.
};

/// Splits @p total (0 or more) between @p people (1 or more).
constexpr SplitBill splitBill(int total, int people) {
    return SplitBill{total / people, total % people};
}

#endif
