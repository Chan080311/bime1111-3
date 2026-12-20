/**
 * @file Coupon.h
 * @brief Coupon definitions, CSV loading, and checkout discount calculation.
 */
#ifndef FOODPANDA_ORDER_COUPON_H
#define FOODPANDA_ORDER_COUPON_H

#include <optional>
#include <string>
#include <string_view>
#include <vector>

enum class CouponType {
    FixedAmount,
    PercentOff,
    FreeDelivery,
};

struct Coupon {
    std::string code;         ///< Uppercase ASCII code, e.g. PANDA50.
    CouponType type = CouponType::FixedAmount;
    int value = 0;            ///< Dollar amount or percentage (1..100).
    int minSubtotal = 0;      ///< Minimum cart subtotal required.
    std::string description;  ///< Short human-readable summary.
};

struct CouponDiscount {
    std::string code;
    int itemDiscount = 0;
    int deliveryDiscount = 0;

    int totalSaved() const { return itemDiscount + deliveryDiscount; }
};

namespace coupons {

/// @return Uppercase copy of ASCII code.
std::string normalizeCode(std::string_view code);

/// @brief Loads coupons from a CSV file; returns empty if file is missing.
std::vector<Coupon> loadCoupons(const std::string& path);

/// @brief Finds a coupon by code (case-insensitive).
const Coupon* findCoupon(const std::vector<Coupon>& list, std::string_view code);

/**
 * @brief Evaluates @p coupon against @p subtotal and @p deliveryFee.
 * @throws std::invalid_argument if subtotal < coupon.minSubtotal.
 */
CouponDiscount evaluateCoupon(const Coupon& coupon, int subtotal, int deliveryFee);

/// @brief Safe evaluation that returns zero discount if threshold is not met.
CouponDiscount previewCoupon(const Coupon& coupon, int subtotal, int deliveryFee);

}  // namespace coupons

#endif
