#include "Util/TextWidth.h"

#include <cstddef>

namespace text {
namespace {

constexpr char32_t kReplacement = 0xFFFD;
constexpr char32_t kMinCodePointByLength[] = {0, 0, 0x80, 0x800, 0x10000};

struct Range {
    char32_t first;
    char32_t last;
};

// Characters that take no column of their own.
constexpr Range kZeroWidth[] = {
    {0x0300, 0x036F},  // combining diacritical marks
    {0x0E31, 0x0E31},  // Thai vowel sign above (mai han-akat)
    {0x0E34, 0x0E3A},  // Thai vowel signs above and below
    {0x0E47, 0x0E4E},  // Thai tone marks and other signs above
    {0x200B, 0x200F},  // zero-width space and direction marks
    {0xFE00, 0xFE0F},  // variation selectors
};

// East Asian wide and fullwidth characters, and the common emoji blocks.
constexpr Range kWide[] = {
    {0x1100, 0x115F},   {0x2E80, 0x303E},   {0x3041, 0x33FF},
    {0x3400, 0x4DBF},   {0x4E00, 0x9FFF},   {0xA000, 0xA4CF},
    {0xAC00, 0xD7A3},   {0xF900, 0xFAFF},   {0xFE30, 0xFE4F},
    {0xFF00, 0xFF60},   {0xFFE0, 0xFFE6},   {0x1F300, 0x1F64F},
    {0x1F900, 0x1F9FF}, {0x20000, 0x2FFFD}, {0x30000, 0x3FFFD},
};

template <std::size_t N>
bool inRanges(char32_t codePoint, const Range (&ranges)[N]) {
    for (const Range& range : ranges) {
        if (codePoint >= range.first && codePoint <= range.last) return true;
    }
    return false;
}

// Decodes the code point that starts at text[index] and moves index past it.
// An invalid or cut-off sequence gives U+FFFD and consumes one byte.
char32_t decodeNext(std::string_view text, std::size_t& index) {
    const auto lead = static_cast<unsigned char>(text[index]);
    if (lead < 0x80) {
        ++index;
        return lead;
    }
    std::size_t length = 0;
    char32_t codePoint = 0;
    if ((lead & 0xE0) == 0xC0) {
        length = 2;
        codePoint = lead & 0x1F;
    } else if ((lead & 0xF0) == 0xE0) {
        length = 3;
        codePoint = lead & 0x0F;
    } else if ((lead & 0xF8) == 0xF0) {
        length = 4;
        codePoint = lead & 0x07;
    } else {
        ++index;
        return kReplacement;
    }
    if (index + length > text.size()) {
        ++index;
        return kReplacement;
    }
    for (std::size_t k = 1; k < length; ++k) {
        const auto next = static_cast<unsigned char>(text[index + k]);
        if ((next & 0xC0) != 0x80) {
            ++index;
            return kReplacement;
        }
        codePoint = (codePoint << 6) | (next & 0x3F);
    }
    if (codePoint < kMinCodePointByLength[length] || codePoint > 0x10FFFF ||
        (codePoint >= 0xD800 && codePoint <= 0xDFFF)) {
        ++index;
        return kReplacement;
    }
    index += length;
    return codePoint;
}

// A CSI consists of ESC [, parameter bytes, intermediate bytes, and a final byte.
std::size_t skipCsi(std::string_view text, std::size_t index) {
    if (text[index] != '\x1B' || text.substr(index, 2) != "\x1B[") return index;
    std::size_t next = index + 2;
    while (next < text.size() && text[next] >= 0x30 && text[next] <= 0x3F) ++next;
    while (next < text.size() && text[next] >= 0x20 && text[next] <= 0x2F) ++next;
    return next < text.size() && text[next] >= 0x40 && text[next] <= 0x7E ? next + 1 : index;
}

}  // namespace

int codePointWidth(char32_t codePoint) {
    if (codePoint < 0x20 || (codePoint >= 0x7F && codePoint < 0xA0)) return 0;
    if (inRanges(codePoint, kZeroWidth)) return 0;
    if (inRanges(codePoint, kWide)) return 2;
    return 1;
}

int displayWidth(std::string_view text) {
    int width = 0;
    std::size_t index = 0;
    while (index < text.size()) {
        const auto next = skipCsi(text, index);
        if (next != index) index = next;
        else width += codePointWidth(decodeNext(text, index));
    }
    return width;
}

std::string fitWidth(std::string_view text, int width) {
    if (width <= 0) return {};
    int used = 0;
    std::size_t index = 0;
    while (index < text.size()) {
        std::size_t next = index;
        const int columns = codePointWidth(decodeNext(text, next));
        if (used + columns > width) break;
        used += columns;
        index = next;
    }
    return std::string(text.substr(0, index));
}

std::string padRight(std::string_view text, int width) {
    std::string fitted = fitWidth(text, width);
    const int gap = width - displayWidth(fitted);
    if (gap > 0) fitted.append(static_cast<std::size_t>(gap), ' ');
    return fitted;
}

std::string padLeft(std::string_view text, int width) {
    std::string fitted = fitWidth(text, width);
    const int gap = width - displayWidth(fitted);
    if (gap <= 0) return fitted;
    return std::string(static_cast<std::size_t>(gap), ' ') + fitted;
}

std::string singleLine(std::string_view text) {
    std::string clean;
    clean.reserve(text.size());
    std::size_t index = 0;
    while (index < text.size()) {
        const auto start = index;
        const char32_t cp = decodeNext(text, index);
        if (cp < 0x20 || (cp >= 0x7F && cp < 0xA0) || cp == 0x2028 || cp == 0x2029)
            clean.push_back(' ');
        else
            clean.append(text.substr(start, index - start));
    }
    return clean;
}

}  // namespace text
