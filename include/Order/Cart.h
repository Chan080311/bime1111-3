/**
 * @file Cart.h
 * @brief CartLine and Cart: what the customer is about to order (new in the final project).
 */
#ifndef FOODPANDA_ORDER_CART_H
#define FOODPANDA_ORDER_CART_H

#include "Menu/Menu.h"

#include <cstddef>
#include <string>
#include <vector>

/**
 * @brief One line of the cart: a dish, how many, and an optional note.
 */
struct CartLine {
    std::string code;   ///< The dish's menu code.
    std::string name;   ///< The dish's name when it was added.
    int unitPrice = 0;  ///< The dish's price when it was added.
    int quantity = 0;   ///< 1..Cart::kMaxQuantity.
    std::string note;   ///< For the kitchen, like "no cilantro"; may be empty.
    std::string category;  ///< Menu category at the time of ordering.
    /// @return unitPrice * quantity.
    int subtotal() const { return unitPrice * quantity; }
};

/**
 * @brief The dishes chosen so far, with undo.
 *
 * Adding a dish that is already in the cart with the same note raises that
 * line's quantity; a different note makes a new line.
 */
class Cart {
public:
    static constexpr int kMaxQuantity = 99;  ///< Most portions of one line.

    /**
     * @brief Adds @p quantity portions of @p item with @p note.
     * @throws std::invalid_argument if the item is sold out, @p quantity is outside
     *         1..kMaxQuantity, or the line would hold more than kMaxQuantity;
     *         the cart is unchanged.
     */
    void add(const MenuItem& item, int quantity, const std::string& note = "", const Menu* menu = nullptr);
    /// Physical portions reserved by all cart lines, including set meals.
    long long stockUsed(std::string_view code, const Menu& menu) const;
    /// Additional portions (or complete sets) that can still be added.
    int remaining(const MenuItem& item, const Menu& menu) const;
    /**
     * @brief Takes back the last add().
     * @return false if there was nothing to undo.
     */
    bool undo();
    /// @brief Empties the cart and its undo history.
    void clear();

    /// @return The lines, in the order they were first added.
    const std::vector<CartLine>& lines() const { return lines_; }
    /// @return The sum of every line's subtotal.
    int total() const;
    /// @return The number of portions in the cart.
    int itemCount() const;
    /// @return true if the cart has no lines.
    bool empty() const { return lines_.empty(); }

private:
    struct Step {
        std::size_t line;  ///< Index into lines_.
        int quantity;      ///< Portions that add() put on that line.
        bool created;      ///< true if add() created the line.
    };
    std::vector<CartLine> lines_;  ///< In the order first added.
    std::vector<Step> history_;    ///< One entry per add(), newest last.
};

#endif
