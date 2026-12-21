#include "Order/OrderCode.h"

#include <cctype>

namespace {

struct Token {
    std::string text;
    bool commaAfter = false;  // so a note keeps its commas: "#no ice, less sugar"
};

std::vector<Token> tokenize(std::string_view line) {
    std::vector<Token> tokens;
    std::string text;
    for (char c : line) {
        if (c == ',' || std::isspace(static_cast<unsigned char>(c))) {
            if (!text.empty()) tokens.push_back(Token{text, false});
            text.clear();
            if (c == ',' && !tokens.empty()) tokens.back().commaAfter = true;
        } else {
            text += c;
        }
    }
    if (!text.empty()) tokens.push_back(Token{text, false});
    return tokens;
}

enum class ItemParse { NotItem, Ok, Bad };

// Reads "A1", "A1x2" or "A1*2". On Bad, error says why.
ItemParse parseItem(const std::string& token, OrderRequest& request, std::string& error) {
    std::size_t i = 0;
    while (i < token.size() && std::isalpha(static_cast<unsigned char>(token[i]))) ++i;
    const std::size_t letters = i;
    while (i < token.size() && std::isdigit(static_cast<unsigned char>(token[i]))) ++i;
    if (letters == 0 || i == letters) return ItemParse::NotItem;

    const std::string code = token.substr(0, i);
    if (!isItemCode(code)) {
        error = "Item code is too long";
        return ItemParse::Bad;
    }
    int quantity = 1;
    if (i < token.size()) {
        const char mark = token[i];
        if (mark != 'x' && mark != 'X' && mark != '*') return ItemParse::NotItem;
        const std::string digits = token.substr(i + 1);
        bool allDigits = !digits.empty() && digits.size() <= 2;
        for (char c : digits) allDigits = allDigits && std::isdigit(static_cast<unsigned char>(c));
        if (!allDigits) {
            error = "Quantity must be a number 1-99";
            return ItemParse::Bad;
        }
        quantity = std::stoi(digits);
        if (quantity < 1) {
            error = "Quantity must be a number 1-99";
            return ItemParse::Bad;
        }
    }
    request = OrderRequest{normalizeItemCode(code), quantity, ""};
    return ItemParse::Ok;
}

void addNote(OrderParseResult& result, const std::string& token, const std::string& note) {
    if (note.empty()) {
        result.errors.push_back({token, "Write the note after #, like #no ice"});
    } else if (result.requests.empty()) {
        result.errors.push_back({token, "A note must come after an item, like A1 #no ice"});
    } else {
        std::string& existing = result.requests.back().note;
        existing = existing.empty() ? note : existing + "; " + note;
    }
}

// Reads a quantity typed apart from its item, as in "A1 x2" or "A1 *2". An
// upper-case "X2" stays an item code, since codes are letters and digits.
bool parseSeparateQuantity(const std::string& token, int& quantity) {
    if (token.size() < 2 || token.size() > 3 || (token[0] != 'x' && token[0] != '*')) return false;
    for (std::size_t i = 1; i < token.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(token[i]))) return false;
    }
    quantity = std::stoi(token.substr(1));
    return quantity >= 1;
}

}  // namespace

OrderParseResult parseOrderCode(std::string_view line) {
    OrderParseResult result;
    const auto tokens = tokenize(line);
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        const std::string& token = tokens[i].text;
        if (token.front() == '#') {
            // A note ends at the next item or note marker. Keep commas between
            // its words.
            std::string note = token.substr(1);
            bool comma = tokens[i].commaAfter;
            while (i + 1 < tokens.size()) {
                const auto& next = tokens[i + 1];
                if (next.text.front() == '#') break;
                OrderRequest ignored;
                std::string ignoredError;
                if (parseItem(next.text, ignored, ignoredError) == ItemParse::Ok) break;
                if (!note.empty()) note += comma ? ", " : " ";
                note += next.text;
                comma = next.commaAfter;
                ++i;
            }
            addNote(result, token, note);
            continue;
        }
        // "A1 x2": the quantity of the item typed just before, if it has none.
        // Checked before item codes because "x2" also reads as code X2; no
        // menu uses X codes, and an upper-case "X2" is still read as a code.
        int quantity = 0;
        if (i > 0 && parseSeparateQuantity(token, quantity)) {
            OrderRequest previous;
            std::string previousError;
            if (parseItem(tokens[i - 1].text, previous, previousError) == ItemParse::Ok &&
                previous.quantity == 1 && !result.requests.empty()) {
                result.requests.back().quantity = quantity;
                continue;
            }
        }
        OrderRequest request;
        std::string error;
        switch (parseItem(token, request, error)) {
            case ItemParse::Ok: result.requests.push_back(request); break;
            case ItemParse::Bad: result.errors.push_back({token, error}); break;
            case ItemParse::NotItem: {
                // "A2 no scallions": words after an item are probably a note
                // without its #. Report them once, with the fix.
                if (!result.requests.empty()) {
                    std::string words = token;
                    while (i + 1 < tokens.size() && tokens[i + 1].text.front() != '#') {
                        OrderRequest next;
                        std::string nextError;
                        if (parseItem(tokens[i + 1].text, next, nextError) != ItemParse::NotItem) break;
                        words += " " + tokens[i + 1].text;
                        ++i;
                    }
                    result.errors.push_back({words, "Not an item code. For a note, type # first, like " +
                                                        result.requests.back().code + " #" + words +
                                                        ". You typed"});
                } else {
                    result.errors.push_back({token, "Not an item code"});
                }
                break;
            }
        }
    }
    return result;
}

std::optional<std::string> suggestItemCode(const Menu& menu, std::string_view unknownCode) {
    (void)menu;
    (void)unknownCode;
    return std::nullopt;
}
