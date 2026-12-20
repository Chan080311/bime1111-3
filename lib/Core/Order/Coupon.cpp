#include "Order/Coupon.h"
#include "Util/Csv.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>

namespace {

bool isBlankLine(const std::string& line) {
    for (const char c : line) {
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') return false;
    }
    return true;
}

std::string lowercase(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return s;
}

CouponType parseType(const std::string& raw) {
    const std::string t = lowercase(raw);
    if (t == "fixed") return CouponType::FixedAmount;
    if (t == "percent") return CouponType::PercentOff;
    if (t == "freeship") return CouponType::FreeDelivery;
    throw std::runtime_error("Unknown coupon type: " + raw);
}

}  // namespace

namespace coupons {

std::string normalizeCode(std::string_view code) {
    std::string out;
    out.reserve(code.size());
    for (const char ch : code) {
        out.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(ch))));
    }
    return out;
}

std::vector<Coupon> loadCoupons(const std::string& path) {
    std::vector<Coupon> result;
    if (path.empty()) return result;

    std::ifstream in(path, std::ios::binary);
    if (!in) return result;

    std::string rawLine;
    bool first = true;
    while (std::getline(in, rawLine)) {
        if (!rawLine.empty() && rawLine.back() == '\r') rawLine.pop_back();
        if (isBlankLine(rawLine)) continue;
        if (first) {
            first = false;
            if (rawLine.rfind("code,", 0) == 0) continue;
        }
        try {
            const auto fields = csv::splitLine(rawLine);
            if (fields.size() < 5) continue;
            Coupon c;
            c.code = normalizeCode(fields[0]);
            c.type = parseType(fields[1]);
            c.value = csv::parseInt(fields[2], "value");
            c.minSubtotal = csv::parseInt(fields[3], "min_subtotal");
            c.description = fields[4];
            if (c.code.empty() || c.value < 0 || c.minSubtotal < 0) continue;
            if (c.type == CouponType::PercentOff && c.value > 100) continue;
            result.push_back(std::move(c));
        } catch (const std::exception&) {
            // Skip malformed coupon lines cleanly.
        }
    }
    return result;
}

const Coupon* findCoupon(const std::vector<Coupon>& list, std::string_view code) {
    const std::string upper = normalizeCode(code);
    for (const auto& c : list) {
        if (c.code == upper) return &c;
    }
    return nullptr;
}

CouponDiscount evaluateCoupon(const Coupon& coupon, int subtotal, int deliveryFee) {
    if (subtotal < coupon.minSubtotal) {
        throw std::invalid_argument(
            "Coupon " + coupon.code + " requires a subtotal of at least $" +
            std::to_string(coupon.minSubtotal) + ".");
    }
    CouponDiscount result;
    result.code = coupon.code;
    switch (coupon.type) {
        case CouponType::FixedAmount:
            result.itemDiscount = std::min(coupon.value, std::max(0, subtotal));
            break;
        case CouponType::PercentOff:
            result.itemDiscount = (std::max(0, subtotal) * coupon.value) / 100;
            break;
        case CouponType::FreeDelivery:
            result.deliveryDiscount = std::max(0, deliveryFee);
            break;
    }
    return result;
}

CouponDiscount previewCoupon(const Coupon& coupon, int subtotal, int deliveryFee) {
    if (subtotal < coupon.minSubtotal) {
        return CouponDiscount{coupon.code, 0, 0};
    }
    return evaluateCoupon(coupon, subtotal, deliveryFee);
}

}  // namespace coupons
