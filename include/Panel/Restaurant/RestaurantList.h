#ifndef FOODPANDA_PANEL_RESTAURANT_RESTAURANTLIST_H
#define FOODPANDA_PANEL_RESTAURANT_RESTAURANTLIST_H

#include "Panel/Panel.h"
#include "Restaurant/RestaurantData.h"

#include <vector>

/// Reads the live filters and sorting each time it draws a page.
class RestaurantList : public Renderable {
public:
    RestaurantList(const RestaurantData& data, int pageSize, bool color = false);

    void nextPage();
    void prevPage();
    void firstPage();
    void setPageSize(int pageSize);
    int getCurrentPage() const;
    int getPageSize() const { return pageSize_; }
    int getTotalPages() const;
    std::vector<Restaurant> getCurrentItems() const;
    void render(std::ostream& out) const override;

private:
    const RestaurantData& data_;
    int pageSize_;
    bool color_;
    int page_ = 1;
};

#endif
