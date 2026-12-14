#ifndef FOODPANDA_PANEL_HISTORY_HISTORYPANEL_H
#define FOODPANDA_PANEL_HISTORY_HISTORYPANEL_H

#include "Order/OrderHistory.h"
#include "Panel/Component/CommandBar.h"
#include "Panel/Panel.h"

#include <vector>

/// Renders a paginated table of past orders, ordered newest to oldest.
class HistoryList : public Renderable {
public:
    HistoryList(const OrderHistory& history, int pageSize, bool color = false);

    void nextPage();
    void prevPage();
    void firstPage();
    void setPageSize(int pageSize);
    int getCurrentPage() const;
    int getPageSize() const { return pageSize_; }
    int getTotalPages() const;
    std::vector<OrderRecord> getCurrentItems() const;
    void render(std::ostream& out) const override;

private:
    const OrderHistory& history_;
    int pageSize_;
    bool color_;
    int page_ = 1;
};

/// The order history screen: title, past orders table, and command prompt.
class HistoryPanel : public Panel {
public:
    HistoryPanel(const OrderHistory& history, int pageSize, const Feedback& feedback, bool color);
    HistoryList& list() { return *list_; }
    const HistoryList& list() const { return *list_; }

private:
    HistoryList* list_;  // Owned by this Panel.
};

/// Renders the full item breakdown of one past order.
class HistoryDetailView : public Renderable {
public:
    HistoryDetailView(const OrderRecord& record, bool color) : record_(record), color_(color) {}
    void render(std::ostream& out) const override;

private:
    const OrderRecord& record_;
    bool color_;
};

/// The single-order detail screen reached from History.
class HistoryDetailPanel : public Panel {
public:
    HistoryDetailPanel(const OrderRecord& record, const Feedback& feedback, bool color);
};

/// Shows lifetime spending totals and spending grouped by restaurant item.
class GrandTotalPanel : public Panel {
public:
    GrandTotalPanel(const OrderHistory& history, const Feedback& feedback, bool color);
};

#endif
