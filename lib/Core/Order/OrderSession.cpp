#include "Order/OrderSession.h"

#include <stdexcept>

void OrderSession::open(const Restaurant& restaurant, const Menu& menu, bool clearCart) {
    restaurant_ = restaurant;
    menu_ = menu;
    if (clearCart) {
        cart_.clear();
        coupon_.reset();
    }
    open_ = true;
}

void OrderSession::close() {
    restaurant_ = Restaurant{0, "", 0, 0};
    menu_ = Menu{};
    cart_.clear();
    coupon_.reset();
    open_ = false;
}

CouponDiscount OrderSession::currentDiscount() const {
    if (!coupon_ || !open_) return CouponDiscount{};
    return coupons::previewCoupon(*coupon_, cart_.total(), restaurant_.deliveryFee);
}

void OrderSession::setNextOrderNumber(int next) {
    if (next > nextOrderNumber_) nextOrderNumber_ = next;
}

int OrderSession::placeOrder() {
    if (cart_.empty()) throw std::logic_error("The cart is empty");
    const int number = nextOrderNumber_++;
    cart_.clear();
    coupon_.reset();
    return number;
}
