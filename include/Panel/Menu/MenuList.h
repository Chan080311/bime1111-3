#ifndef FOODPANDA_PANEL_MENU_MENULIST_H
#define FOODPANDA_PANEL_MENU_MENULIST_H

#include "Order/ItemRating.h"
#include "Order/OrderSession.h"
#include "Panel/Component/Terminal.h"
#include "Panel/Panel.h"

#include <cstddef>

inline constexpr int kMenuCellWidth = 63;
inline constexpr int kMenuContentWidth = kMenuCellWidth - 2;
inline constexpr int kCartContentWidth = ui::kWidth - kMenuCellWidth - 5;

/// Renders the rows of one menu page. The surrounding panel adds the frame.
class MenuList : public Renderable {
public:
    MenuList(const Menu& menu, bool color, int pageSize = 5, const Cart* cart = nullptr,
             const ItemRatingStore* ratings = nullptr, const OrderSession* session = nullptr)
        : menu_(menu), color_(color), pageSize_(pageSize), cart_(cart),
          ratings_(ratings), session_(session) {}
    void firstPage() { page_ = 0; }
    void setPageSize(int pageSize);
    int getPageSize() const { return pageSize_; }
    bool turnPage(bool forward);
    void render(std::ostream& out) const override;

private:
    std::vector<std::vector<std::string>> pages() const;

    const Menu& menu_;
    bool color_;
    int pageSize_;
    std::size_t page_ = 0;
    const Cart* cart_;
    const ItemRatingStore* ratings_;
    const OrderSession* session_;
};

class CartView : public Renderable {
public:
    CartView(const Cart& cart, bool color) : cart_(cart), session_(nullptr), color_(color) {}
    CartView(const OrderSession& session, bool color)
        : cart_(session.cart()), session_(&session), color_(color) {}
    void render(std::ostream& out) const override;

private:
    const Cart& cart_;
    const OrderSession* session_;
    bool color_;
};

struct Receipt {
    std::string restaurant;
    std::vector<CartLine> lines;
    int total = 0;
    int number = 0;
    std::string code;
    int deliveryFee = 0;
    int ordersAhead = 0;  ///< Orders the kitchen makes before this one.
    int waitMinutes = 0;  ///< Estimated minutes until pick-up; 0 hides the line.
    std::string couponCode;
    int discount = 0;
    int roseFee = 0;
    std::string note;
    bool blindBox = false;      ///< A blind box was opened for this order.
    std::string figureName;     ///< Empty for an empty box.
    std::string figureRarity;   ///< Like Rare.
    int figureChance = 0;       ///< Percent chance of what came out (the empty box too).
    bool figureNew = false;     ///< First time the customer got this figure.
    std::string figureMessage;  ///< The lines for this draw.
    int dealSavings = 0;        ///< What the set meals saved against ordering their dishes alone.
    int splitPeople = 0;        ///< How many people share the bill; below 2 hides the split.
};

/// Formats cart/order lines (quantity, name, subtotal and optional note) for a box of @p width columns.
std::vector<std::string> orderRows(const std::vector<CartLine>& lines, int width, bool color);

class ReceiptView : public Renderable {
public:
    ReceiptView(const Receipt& receipt, bool color) : receipt_(receipt), color_(color) {}
    void render(std::ostream& out) const override;

private:
    const Receipt& receipt_;
    bool color_;
};

#endif
