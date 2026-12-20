#ifndef FOODPANDA_PANEL_COMPONENT_TERMINAL_H
#define FOODPANDA_PANEL_COMPONENT_TERMINAL_H

#include <ostream>
#include <string>
#include <string_view>
#include <vector>

namespace ui {

inline constexpr int kWidth = 96;
inline constexpr int kContentWidth = kWidth - 4;
inline constexpr char kVertical[] = "\xE2\x94\x82";
inline constexpr char kDot[] = " \xC2\xB7 ";
inline constexpr char kTimes[] = " \xC3\x97 ";

enum class Style { Plain, Title, Bold, Dim, Success, Error, Warning };

std::string styled(std::string_view value, Style style, bool color);
std::string clip(std::string_view value, int width);
// Plain text, wrapped to a width of at least two columns.
std::vector<std::string> wrap(std::string_view value, int width);
std::string formatPrice(int amount);
std::string formatRating(int tenths);
std::string amountRow(std::string_view label, std::string_view amount, int width, bool color);

enum class Rule { Top, Middle, Bottom, Split, SplitBottom };
// split is the width of the left cell, between its two vertical edges.
void rule(std::ostream& out, Rule edge, int split = 0);
// Content may include SGR. Callers fit cells before styling them.
void row(std::ostream& out, std::string_view content);
void columns(std::ostream& out, std::string_view left, int leftWidth, std::string_view right);

}  // namespace ui

#endif
