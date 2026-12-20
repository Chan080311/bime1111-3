/**
 * @file FavoritesPanel.h
 * @brief Displays top most-ordered dishes from order history for one-step quick reordering.
 */
#ifndef FOODPANDA_PANEL_FAVORITES_FAVORITESPANEL_H
#define FOODPANDA_PANEL_FAVORITES_FAVORITESPANEL_H

#include "Order/OrderHistory.h"
#include "Order/SalesAnalytics.h"
#include "Panel/Panel.h"

#include <vector>

class FavoritesView : public Renderable {
public:
    FavoritesView(const OrderHistory& history, bool color);

    /// @return Top favorite dishes (up to 5), ranked by total quantity ordered.
    std::vector<ItemSalesStat> topFavorites() const;

    void render(std::ostream& out) const override;

private:
    const OrderHistory& history_;
    bool color_;
};

#endif
