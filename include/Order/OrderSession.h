/**
 * @file OrderSession.h
 * @brief OrderSession: the restaurant being ordered from, its menu, cart, and coupon.
 */
#ifndef FOODPANDA_ORDER_ORDERSESSION_H
#define FOODPANDA_ORDER_ORDERSESSION_H

#include "Menu/Menu.h"
#include "Order/Cart.h"
#include "Order/Coupon.h"
#include "Restaurant/Restaurant.h"

#include <optional>

/**
 * @brief What the menu page shows: one open restaurant, its menu, cart, and active coupon.
 *
 * The menu page's components keep a reference to the session and read it each
 * time they are drawn, the same way StatusBar reads RestaurantData.
 */
class OrderSession {
public:
    /// @brief Opens @p restaurant with @p menu and an empty cart.
    void open(const Restaurant& restaurant, const Menu& menu, bool clearCart = true);
    /// @brief Closes the restaurant and empties the cart.
    void close();
    /// @return true if a restaurant is open.
    bool isOpen() const { return open_; }

    /// @return The open restaurant (unspecified if none is open).
    const Restaurant& restaurant() const { return restaurant_; }
    /// @return The open restaurant's menu (empty if none is open).
    const Menu& menu() const { return menu_; }
    /// @return The cart, to add and undo.
    Cart& cart() { return cart_; }
    /// @return The cart, read-only.
    const Cart& cart() const { return cart_; }

    /// @brief Applies or replaces the active coupon for the current cart.
    void setCoupon(Coupon coupon) { coupon_ = std::move(coupon); }
    /// @brief Clears any active coupon.
    void clearCoupon() { coupon_.reset(); }
    /// @return Active coupon, if any.
    const std::optional<Coupon>& coupon() const { return coupon_; }
    /// @return Current coupon discount preview (0 if no coupon or subtotal below minimum).
    CouponDiscount currentDiscount() const;

    /// @brief Advances the next order number so persisted journals stay monotonic.
    void setNextOrderNumber(int next);

    /**
     * @brief Places the order in the cart and empties the cart.
     * @return The order number, counting from 1 (or the resumed journal sequence).
     * @throws std::logic_error if the cart is empty.
     */
    int placeOrder();
    int nextOrderNumber() const { return nextOrderNumber_; }

private:
    bool open_ = false;
    Restaurant restaurant_{0, "", 0, 0};
    Menu menu_;
    Cart cart_;
    std::optional<Coupon> coupon_;
    int nextOrderNumber_ = 1;
};

#endif
