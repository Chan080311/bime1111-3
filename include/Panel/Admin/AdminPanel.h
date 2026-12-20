/**
 * @file AdminPanel.h
 * @brief Merchant admin panel for PIN-protected price and sold-out management.
 */
#ifndef FOODPANDA_PANEL_ADMIN_ADMINPANEL_H
#define FOODPANDA_PANEL_ADMIN_ADMINPANEL_H

#include "Menu/Menu.h"
#include "Panel/Panel.h"
#include "Restaurant/RestaurantData.h"

#include <optional>
#include <string>

struct AdminState {
    bool unlocked = false;
    std::optional<Restaurant> restaurant;
    Menu menu;
};

class AdminView : public Renderable {
public:
    AdminView(const RestaurantData& data, const AdminState& state, bool color);
    void render(std::ostream& out) const override;

private:
    const RestaurantData& data_;
    const AdminState& state_;
    bool color_;
};

#endif
