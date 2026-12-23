#include "Panel/Menu/MenuPanel.h"
#include "Panel/Component/Title.h"

#include <memory>
#include <sstream>
#include <utility>

namespace {

class MenuColumns : public Panel {
public:
    MenuColumns(const OrderSession& session, bool color, int pageSize, const ItemRatingStore* ratings) {
        auto menu = std::make_unique<MenuList>(session.menu(), color, pageSize, &session.cart(),
                                               ratings, &session);
        list_ = menu.get();
        addComponent(std::move(menu));
        auto cart = std::make_unique<CartView>(session, color);
        cart_ = cart.get();
        addComponent(std::move(cart));
    }

    MenuList& list() { return *list_; }

    void render(std::ostream& out) const override {
        std::stringstream menu, cart;
        list_->render(menu);
        cart_->render(cart);
        ui::rule(out, ui::Rule::Split, kMenuCellWidth);
        for (std::string left, right;;) {
            const bool hasMenuRow = static_cast<bool>(std::getline(menu, left));
            const bool hasCartRow = static_cast<bool>(std::getline(cart, right));
            if (!hasMenuRow && !hasCartRow) break;
            ui::columns(out, hasMenuRow ? left : "", kMenuCellWidth, hasCartRow ? right : "");
        }
        ui::rule(out, ui::Rule::SplitBottom, kMenuCellWidth);
    }

private:
    MenuList* list_;
    CartView* cart_;
};

}  // namespace

MenuPanel::MenuPanel(const OrderSession& session, const Feedback& feedback, bool color, int pageSize,
                     const ItemRatingStore* ratings) {
    addComponent(std::make_unique<Title>("Menu", color, &session.restaurant().name));
    auto columns = std::make_unique<MenuColumns>(session, color, pageSize, ratings);
    list_ = &columns->list();
    addComponent(std::move(columns));
    addComponent(std::make_unique<CommandBar>(feedback, color,
        std::initializer_list<std::string_view>{
            "A1x2 B1 #note  Add    u  Undo    reset cart    coupon CODE / coupons",
            "pay  Check out    n / p  Pages    show 8  Page size    b  Back",
            "again  Reorder    qr  Phone menu    history    help / q"
        }, "Order > "));
}
