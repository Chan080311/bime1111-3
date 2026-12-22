#include "Panel/Figures/FiguresPanel.h"
#include "Panel/Component/Terminal.h"
#include "Util/TextWidth.h"

#include <string>

namespace {

ui::Style styleFor(Rarity rarity) {
    switch (rarity) {
        case Rarity::Common: return ui::Style::Plain;
        case Rarity::Rare: return ui::Style::Success;
        case Rarity::Secret: return ui::Style::Warning;
    }
    return ui::Style::Plain;
}

}  // namespace

void FiguresView::render(std::ostream& out) const {
    ui::rule(out, ui::Rule::Middle);
    const FigureSeries& series = collection_.series();
    if (!collection_.active()) {
        ui::row(out, ui::styled("No figure series this season.", ui::Style::Dim, color_));
        ui::rule(out, ui::Rule::Bottom);
        return;
    }
    const int total = static_cast<int>(series.figures.size());
    ui::row(out, ui::styled("Collected " + std::to_string(collection_.owned()) + " / " + std::to_string(total) +
                                "   Every paid order opens one blind box.",
                            ui::Style::Bold, color_));
    ui::rule(out, ui::Rule::Middle);
    ui::row(out, ui::styled("    Figure                              Rarity    Chance   Owned", ui::Style::Dim, color_));
    for (const auto& figure : series.figures) {
        const int count = collection_.count(figure.id);
        const std::string mark = count > 0 ? "[x] " : "[ ] ";
        const std::string name = count > 0 ? figure.name : "???";
        const std::string row = mark + text::padRight(name, 36) +
                                text::padRight(rarityName(figure.rarity), 10) +
                                text::padRight(std::to_string(figure.chance) + "%", 9) +
                                (count > 0 ? "x" + std::to_string(count) : "-");
        ui::row(out, ui::styled(row, count > 0 ? styleFor(figure.rarity) : ui::Style::Dim, color_));
    }
    ui::row(out, ui::styled("    " + text::padRight("(empty box)", 46) + std::to_string(series.missChance()) + "%",
                            ui::Style::Dim, color_));
    ui::rule(out, ui::Rule::Middle);
    const int left = collection_.drawsUntilPity();
    ui::row(out, "Pity: a Rare or Secret figure is sure within " + std::to_string(left) +
                     (left == 1 ? " order." : " orders."));
    ui::row(out, ui::styled("(After " + std::to_string(kPityAfter) +
                                " orders in a row without one, the next box always has one.)",
                            ui::Style::Dim, color_));
    ui::rule(out, ui::Rule::Bottom);
}
