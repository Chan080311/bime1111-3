#ifndef FOODPANDA_PANEL_MENU_MENUPANEL_H
#define FOODPANDA_PANEL_MENU_MENUPANEL_H

#include "Panel/Component/CommandBar.h"
#include "Panel/Menu/MenuList.h"

class MenuPanel : public Panel {
public:
    MenuPanel(const OrderSession& session, const Feedback& feedback, bool color, int pageSize,
              const ItemRatingStore* ratings = nullptr);
    MenuList& list() { return *list_; }

private:
    MenuList* list_;  // Owned by the columns panel.
};

#endif
