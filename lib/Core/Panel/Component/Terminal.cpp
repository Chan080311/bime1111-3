#include "Panel/Component/Terminal.h"
#include "Util/TextWidth.h"

#include <cstddef>

namespace ui {
namespace {

const char* sgr(Style style) {
    switch (style) {
        case Style::Title: return "\x1B[1;97;48;5;198m";
        case Style::Bold: return "\x1B[1m";
        case Style::Dim: return "\x1B[2m";
        case Style::Success: return "\x1B[32m";
        case Style::Error: return "\x1B[31m";
        case Style::Warning: return "\x1B[33m";
        case Style::Plain: return "";
    }
    return "";
}

void horizontal(std::ostream& out, int width) {
    for (int i = 0; i < width; ++i) out << "\xE2\x94\x80";
}

void contentCell(std::ostream& out, std::string_view value, int width) {
    const int padding = width - text::displayWidth(value);
    out << ' ' << value << std::string(static_cast<std::size_t>(padding + 1), ' ') << kVertical;
}

}  // namespace

std::string styled(std::string_view value, Style style, bool color) {
    if (!color || style == Style::Plain || value.empty()) return std::string(value);
    return sgr(style) + std::string(value) + "\x1B[0m";
}

std::string clip(std::string_view value, int width) {
    const std::string clean = text::singleLine(value);
    if (text::displayWidth(clean) <= width) return clean;
    return text::fitWidth(clean, width - 1) + "\xE2\x80\xA6";
}

std::vector<std::string> wrap(std::string_view value, int width) {
    const std::string clean = text::singleLine(value);
    std::string_view remaining(clean);
    std::vector<std::string> lines;
    while (!remaining.empty()) {
        const auto fitted = text::fitWidth(remaining, width);
        std::size_t used = fitted.size();
        if (used != remaining.size() && remaining[used] != ' ') {
            const auto space = fitted.find_last_of(' ');
            if (space != std::string::npos && space != 0) used = space;
        }
        lines.emplace_back(remaining.substr(0, used));
        remaining.remove_prefix(used);
        const auto start = remaining.find_first_not_of(' ');
        remaining.remove_prefix(start == std::string::npos ? remaining.size() : start);
    }
    return lines;
}

std::string formatPrice(int amount) { return "$" + std::to_string(amount); }

std::string formatRating(int tenths) {
    return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10);
}

std::string amountRow(std::string_view label, std::string_view amount, int width, bool color) {
    const int gap = width - text::displayWidth(label) - text::displayWidth(amount);
    return std::string(label) + std::string(static_cast<std::size_t>(gap), ' ') +
           ui::styled(amount, ui::Style::Bold, color);
}

void rule(std::ostream& out, Rule edge, int split) {
    const bool top = edge == Rule::Top;
    const bool bottom = edge == Rule::Bottom || edge == Rule::SplitBottom;
    out << (top ? "\xE2\x94\x8C" : bottom ? "\xE2\x94\x94" : "\xE2\x94\x9C");
    if (edge == Rule::Split || edge == Rule::SplitBottom) {
        horizontal(out, split);
        out << (bottom ? "\xE2\x94\xB4" : "\xE2\x94\xAC");
        horizontal(out, kWidth - split - 3);
    } else {
        horizontal(out, kWidth - 2);
    }
    out << (top ? "\xE2\x94\x90" : bottom ? "\xE2\x94\x98" : "\xE2\x94\xA4") << '\n';
}

void row(std::ostream& out, std::string_view content) {
    out << kVertical;
    contentCell(out, content, kContentWidth);
    out << '\n';
}

void columns(std::ostream& out, std::string_view left, int leftWidth, std::string_view right) {
    out << kVertical;
    contentCell(out, left, leftWidth - 2);
    contentCell(out, right, kWidth - leftWidth - 5);
    out << '\n';
}

}  // namespace ui
