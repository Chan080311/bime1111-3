/**
 * @file FiguresPanel.h
 * @brief Shows the panda figure collection and every figure's chance.
 */
#ifndef FOODPANDA_PANEL_FIGURES_FIGURESPANEL_H
#define FOODPANDA_PANEL_FIGURES_FIGURESPANEL_H

#include "Order/Figures.h"
#include "Panel/Panel.h"

class FiguresView : public Renderable {
public:
    FiguresView(const FigureCollection& collection, bool color) : collection_(collection), color_(color) {}
    void render(std::ostream& out) const override;

private:
    const FigureCollection& collection_;
    bool color_;
};

#endif
