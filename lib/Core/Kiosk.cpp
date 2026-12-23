#include "Kiosk.h"
#include "Menu/Language.h"
#include "Order/Budget.h"
#include "Order/OrderCode.h"
#include "Order/SplitBill.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <optional>
#include <iomanip>
#include <random>
#include <set>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

namespace {

using ui::Style;

bool isInteger(const std::string& token) {
    const std::size_t start = !token.empty() && (token.front() == '+' || token.front() == '-') ? 1 : 0;
    return start < token.size() && token.find_first_not_of("0123456789", start) == std::string::npos;
}

int integer(const std::string& token, const char* hint) {
    if (isInteger(token)) {
        try {
            return std::stoi(token);
        } catch (const std::out_of_range&) {
            // Treat an out-of-range integer as invalid command input.
        }
    }
    throw std::invalid_argument(hint);
}

int minimumRating(const std::string& token) {
    constexpr auto hint = "Enter a rating from 0 to 5 stars, like rating 4.5.";
    if (isInteger(token)) {
        const int value = integer(token, hint);
        if (value >= 0 && value <= 50) return value <= 5 ? value * 10 : value;
    } else {
        const std::size_t start = !token.empty() && token.front() == '+' ? 1 : 0;
        if (token.find('.') != std::string::npos &&
            token.find_first_not_of("0123456789.", start) == std::string::npos) {
            try {
                std::size_t used = 0;
                const double stars = std::stod(token, &used);
                if (used == token.size() && stars >= 0 && stars <= 5)
                    return static_cast<int>(std::lround(stars * 10));
            } catch (const std::invalid_argument&) {
                // The token did not contain a number.
            } catch (const std::out_of_range&) {
                // The token did not fit a double.
            }
        }
    }
    throw std::invalid_argument(hint);
}

// Commands are case-insensitive; order notes after '#' keep their case, so
// order lines are never lowercased as a whole.
std::string lowercase(std::string text) {
    for (char& ch : text) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return text;
}

// The command word of a line that holds exactly one word, lowercased; otherwise empty.
std::string singleCommand(const std::string& line) {
    std::istringstream input(line);
    std::string command, extra;
    input >> command;
    return input >> extra ? std::string() : lowercase(command);
}

std::string join(const std::vector<std::string>& parts, const char* separator) {
    std::string result;
    for (const auto& part : parts) result += (result.empty() ? "" : separator) + part;
    return result;
}

std::string lastOrderReminder(const OrderRecord& order) {
    std::vector<std::string> items;
    items.reserve(order.lines.size() + (order.roseFee > 0 ? 1u : 0u));
    for (const auto& line : order.lines) {
        std::string entry = std::to_string(line.quantity) + ui::kTimes + line.name;
        if (!line.note.empty()) entry += " (#" + line.note + ")";
        items.push_back(std::move(entry));
    }
    if (order.roseFee > 0) items.push_back("Rose add-on");
    return "Last order (" + order.code + "): " + join(items, ", ") + ". Type again to reorder.";
}

bool oneEditApart(std::string_view shorter, std::string_view longer) {
    if (longer.size() - shorter.size() > 1) return false;
    const auto diff = std::mismatch(shorter.begin(), shorter.end(), longer.begin());
    if (diff.first == shorter.end()) return longer.size() != shorter.size();
    const bool sameLength = shorter.size() == longer.size();
    return std::equal(diff.first + (sameLength ? 1 : 0), shorter.end(), diff.second + 1);
}

std::optional<std::string> nearbyCode(const Menu& menu, std::string_view code) {
    if (const auto suggestion = suggestItemCode(menu, code)) return suggestion;
    // The Order module's suggestion hook is a stub in the current build.
    std::optional<std::string> match;
    for (const auto& item : menu.items()) {
        const std::string_view candidate = item.code;
        if (code.size() <= candidate.size() ? !oneEditApart(code, candidate)
                                            : !oneEditApart(candidate, code)) continue;
        if (match) return std::nullopt;
        match = item.code;
    }
    return match;
}

}  // namespace

Kiosk::Kiosk(DeliveryApp& app, MenuLoader loadMenu, DealLoader loadDeals, MenuSaver saveMenu)
    : app_(app),
      loadMenu_(std::move(loadMenu)),
      loadDeals_(std::move(loadDeals)),
      saveMenu_(std::move(saveMenu)) {
    if (loadDeals_) app_.setDealLoader(loadDeals_);
    if (const auto& draft = app_.savedDraft()) {
        app_.setMessage("Saved cart found for " + draft->restaurantName + " (" +
                            std::to_string(draft->itemCount()) +
                            " items). Type resume to continue.",
                        Style::Warning);
    } else {
        app_.setMessage("Welcome! Enter a restaurant ID to see its menu.");
    }
}

bool Kiosk::handle(const std::string& line) {
    std::istringstream input(line);
    std::string command, extra;
    input >> command;
    command = lowercase(command);
    const bool single = !(input >> extra);
    if (single && command == "q") return false;
    // Only the very next command can confirm leaving the menu.
    leaveConfirmed_ = leaveRequested_;
    leaveRequested_ = false;

    if (app_.page() == DeliveryApp::Page::Receipt) {
        if (command.empty()) {
            app_.session().close();
            app_.showPage(DeliveryApp::Page::Restaurants);
            app_.setMessage("Ready for a new order.");
        } else if (single && command == "figures") {
            app_.session().close();
            app_.showPage(DeliveryApp::Page::Figures);
            app_.setMessage("Press Enter or type b to return to restaurants.");
        } else if (single && command == "rate") {
            if (app_.startRatingLatest()) {
                app_.setMessage("Rate each dish 1-5 (optional #note), s to skip, or b to finish.");
            } else {
                app_.setMessage("There are no dishes to rate.", Style::Warning);
            }
        } else if (single && command == "save") {
            try {
                app_.setMessage("Receipt saved to " + app_.saveReceipt() + ".", Style::Success);
            } catch (const std::exception& e) {
                app_.setMessage(e.what(), Style::Error);
            }
        } else if (command == "split") {
            try {
                const std::string hint = "Enter how many people share the bill (1-" +
                                         std::to_string(kMaxSplitPeople) + "), like split 3.";
                std::string trailing;
                const int people = integer(extra, hint.c_str());
                if (input >> trailing || people < 1 || people > kMaxSplitPeople)
                    throw std::invalid_argument(hint);
                app_.splitReceipt(people);
                app_.setMessage(people == 1 ? "The bill is not split."
                                            : "Bill split between " + std::to_string(people) + " people.",
                                Style::Success);
            } catch (const std::exception& e) {
                app_.setMessage(e.what(), Style::Error);
            }
        } else {
            app_.setMessage("Type rate, split 3 or save, or press Enter to return to restaurants.",
                            Style::Warning);
        }
    } else if (app_.page() == DeliveryApp::Page::Rate) {
        if (single && command == "b") {
            app_.session().close();
            app_.showPage(DeliveryApp::Page::Restaurants);
            app_.setMessage("Ratings saved. Ready for a new order.", Style::Success);
        } else if (single && (command == "s" || command == "skip")) {
            if (app_.advanceRate()) {
                app_.setMessage("Skipped. Rate the next dish (1-5 [#note]) or s to skip.");
            } else {
                app_.session().close();
                app_.showPage(DeliveryApp::Page::Restaurants);
                app_.setMessage("Finished rating! Your ratings will remind you next time.", Style::Success);
            }
        } else {
            const CartLine* current = app_.currentRateItem();
            if (!current) {
                app_.session().close();
                app_.showPage(DeliveryApp::Page::Restaurants);
                app_.setMessage("Finished rating!", Style::Success);
            } else {
                std::string note;
                std::string head = line;
                const std::size_t hashPos = line.find('#');
                if (hashPos != std::string::npos) {
                    head = line.substr(0, hashPos);
                    note = line.substr(hashPos + 1);
                    const std::size_t first = note.find_first_not_of(" 	");
                    note = first == std::string::npos ? "" : note.substr(first);
                }
                std::istringstream hs(head);
                std::string scoreTok, trailing;
                hs >> scoreTok;
                try {
                    if (scoreTok.empty() || (hs >> trailing)) {
                        throw std::invalid_argument("Enter 1-5 (optional #note), s to skip, or b to finish.");
                    }
                    const int score = integer(scoreTok, "Enter a rating from 1 to 5.");
                    if (score < 1 || score > 5) {
                        throw std::invalid_argument("Enter a rating from 1 to 5.");
                    }
                    ItemRating rating{app_.rateRestaurantId(), current->code, current->name, score, note};
                    app_.ratings().set(rating);
                    if (!app_.ratingsPath().empty()) {
                        app_.ratings().saveCsv(app_.ratingsPath());
                    }
                    const std::string savedMsg = "Saved " + current->name + ": [" +
                                                 ItemRatingStore::badge(score) + "]" +
                                                 (note.empty() ? "" : " " + note) + ".";
                    if (app_.advanceRate()) {
                        app_.setMessage(savedMsg + " Rate next dish.", Style::Success);
                    } else {
                        app_.session().close();
                        app_.showPage(DeliveryApp::Page::Restaurants);
                        app_.setMessage(savedMsg + " All dishes rated!", Style::Success);
                    }
                } catch (const std::exception& e) {
                    app_.setMessage(e.what(), Style::Error);
                }
            }
        }
    } else if (app_.page() == DeliveryApp::Page::Help) {
        if (command.empty() || (single && command == "b")) {
            app_.showPage(beforeHelp_);
            app_.setMessage("");
        }
    } else if (app_.page() == DeliveryApp::Page::Qr) {
        if (command.empty() || (single && command == "b")) {
            app_.showPage(DeliveryApp::Page::Menu);
            app_.setMessage("Back to menu. Your cart is saved.");
        } else {
            app_.setMessage("Press Enter or type b to go back to the menu.", Style::Warning);
        }
    } else if (command == "reset" &&
               (app_.page() == DeliveryApp::Page::Menu || app_.page() == DeliveryApp::Page::Spin)) {
        std::string trailing;
        auto& cart = app_.session().cart();
        if (lowercase(extra) != "cart" || (input >> trailing)) {
            app_.setMessage("Type reset cart to clear your cart.", Style::Error);
        } else if (cart.empty()) {
            app_.setMessage("Your cart is already empty.", Style::Warning);
        } else {
            cart.clear();
            app_.session().clearCoupon();
            app_.discardDraft();
            app_.setMessage("Cart cleared.", Style::Success);
        }
    } else if (command == "lang" && app_.page() != DeliveryApp::Page::GrandTotal &&
               app_.page() != DeliveryApp::Page::HistoryDetail &&
               app_.page() != DeliveryApp::Page::Stats &&
               app_.page() != DeliveryApp::Page::Admin &&
               app_.page() != DeliveryApp::Page::Favorites &&
               app_.page() != DeliveryApp::Page::Figures) {
        switchLanguage(line);
    } else if (app_.page() == DeliveryApp::Page::Spin) {
        if (single && command == "b") { app_.showPage(DeliveryApp::Page::Restaurants); app_.setMessage("Back to restaurants."); }
        else if (single && command == "pay") {
            if (app_.session().cart().empty()) app_.setMessage("Add an item before checking out.", Style::Error);
            else {
                beforeCheckout_ = DeliveryApp::Page::Spin;
                app_.showPage(DeliveryApp::Page::Checkout);
                app_.setMessage("Would you like to add a rose ($" + std::to_string(DeliveryApp::kRosePrice) + ") to your delivery?");
            }
        } else if (single && command == "u") {
            if (app_.session().cart().undo()) {
                app_.persistDraft();
                app_.setMessage("Undid the last add.", Style::Success);
            } else {
                app_.setMessage("There is nothing to undo.", Style::Success);
            }
        }
        else if (single && isInteger(command)) {
            try { openRestaurant(integer(command, "Enter a restaurant ID, like 101."), true); }
            catch (const std::exception& e) { app_.setMessage(e.what(), Style::Error); }
        }
        else if (single && command == "start") {
            const auto& choices = app_.spinChoices();
            if (choices.empty()) app_.setMessage("No dishes match the current settings.", Style::Error);
            else { static std::mt19937 rng(std::random_device{}()); std::uniform_int_distribution<int> pick(0, static_cast<int>(choices.size() - 1)); app_.setSpinResult(pick(rng)); app_.setMessage("Type the selected dish code to add it to your cart.", Style::Success); }
        } else if (single && command == "veg") { app_.setSpinVeg(true); refreshSpinChoices(); app_.setMessage("Vegetarian filter enabled. " + std::to_string(app_.spinChoices().size()) + " dishes match.", Style::Success); }
        else if (command == "budget") {
            std::istringstream arguments(line);
            std::string ignored, amount, extraArg;
            arguments >> ignored >> amount;
            arguments >> extraArg;
            try { if (amount.empty() || !extraArg.empty()) throw std::invalid_argument("Enter a price limit, like budget 100."); int value = integer(amount, "Enter a price limit, like budget 100."); if (value < 0) throw std::invalid_argument("Budget must be $0 or more."); app_.setSpinBudget(value); refreshSpinChoices(); app_.setMessage("Budget set to $" + std::to_string(value) + " with delivery. " + std::to_string(app_.spinChoices().size()) + " dishes cost $" + std::to_string(value) + " or less with delivery.", Style::Success); }
            catch (const std::exception& e) { app_.setMessage(e.what(), Style::Error); }
        } else if (single && command == "all") { app_.setSpinVeg(false); app_.setSpinBudget(-1); refreshSpinChoices(); app_.setMessage("Filters cleared.", Style::Success); }
        else if (!command.empty()) {
            const auto& choices = app_.spinChoices();
            const OrderParseResult parsed = parseOrderCode(line);
            if (!parsed.requests.empty()) {
                if (app_.spinResult() < 0 || choices.empty()) { app_.setMessage("Type start first to choose a restaurant.", Style::Error); }
                else {
                    const auto& selected = choices[static_cast<std::size_t>(app_.spinResult())];
                    const bool matchesWinner = std::all_of(parsed.requests.begin(), parsed.requests.end(),
                        [&](const OrderRequest& request) { return request.code == selected.item.code; });
                    if (!matchesWinner) {
                        app_.setMessage("The selected dish is " + selected.item.code + " (" + selected.item.name + ").", Style::Error);
                    } else {
                        const Menu menu = menuFor(selected.restaurant.id);
                        if (!app_.session().isOpen() || app_.session().restaurant().id != selected.restaurant.id)
                            app_.session().open(selected.restaurant, menu);
                        addOrderLine(line);
                    }
                }
            } else app_.setMessage("Use start, budget 100, veg, or b.", Style::Error);
        }
    } else if (app_.page() == DeliveryApp::Page::GrandTotal) {
        if (command.empty() || (single && command == "b")) {
            app_.showPage(DeliveryApp::Page::History);
            app_.setMessage("");
        } else {
            app_.setMessage("Press Enter or type b to return to history.", Style::Warning);
        }
    } else if (single && (command == "help" || command == "?")) {
        beforeHelp_ = app_.page();
        app_.showPage(DeliveryApp::Page::Help);
        app_.setMessage("");
    } else if (app_.page() == DeliveryApp::Page::Checkout) {
        if (single && (command == "y" || command == "yes")) {
            checkout(true);
            if (app_.page() == DeliveryApp::Page::Receipt) {
                app_.setMessage("Your order is confirmed with a rose.", Style::Success);
            }
        } else if (command.empty() || (single && (command == "n" || command == "no"))) {
            checkout(false);
        } else if (single && command == "b") {
            app_.showPage(beforeCheckout_);
            app_.setMessage(beforeCheckout_ == DeliveryApp::Page::Spin ? "Back to spin." : "Back to menu.");
        } else {
            app_.setMessage("Enter y to add a rose ($" + std::to_string(DeliveryApp::kRosePrice) +
                            "), n or Enter to pay without it, or b to go back.", Style::Warning);
        }
    } else if (app_.page() == DeliveryApp::Page::HistoryDetail) {
        if (command.empty() || (single && (command == "b" || command == "history"))) {
            app_.showPage(DeliveryApp::Page::History);
            app_.setMessage("");
        } else if (single && command == "reorder") {
            reorderByCode(app_.selectedHistoryOrder().code);
        } else {
            app_.setMessage("Press Enter or type b to return to history (or reorder to order again).",
                            Style::Warning);
        }
    } else if (app_.page() == DeliveryApp::Page::Stats) {
        handleStatsCommand(lowercase(line));
    } else if (app_.page() == DeliveryApp::Page::Admin) {
        handleAdminCommand(line);
    } else if (app_.page() == DeliveryApp::Page::Favorites) {
        handleFavoritesCommand(lowercase(line));
    } else if (app_.page() == DeliveryApp::Page::Figures) {
        if (command.empty() || (single && command == "b")) {
            app_.showPage(DeliveryApp::Page::Restaurants);
            app_.setMessage("");
        } else {
            app_.setMessage("Press Enter or type b to return to restaurants.", Style::Warning);
        }
    } else if (single && command == "history") {
        if (app_.page() == DeliveryApp::Page::Restaurants || app_.page() == DeliveryApp::Page::Menu)
            beforeHistory_ = app_.page();
        openHistory();
    } else if (!command.empty()) {
        if (command == "show" &&
            (app_.page() == DeliveryApp::Page::Restaurants ||
             app_.page() == DeliveryApp::Page::Menu ||
             app_.page() == DeliveryApp::Page::History)) {
            handleShowCommand(lowercase(line));
        } else if (app_.page() == DeliveryApp::Page::Menu) {
            handleMenuCommand(line, command, single);
        } else if (app_.page() == DeliveryApp::Page::History) {
            handleHistoryCommand(lowercase(line));
        } else {
            handleRestaurantCommand(lowercase(line));
        }
    }
    return true;
}

void Kiosk::run(std::istream& in, std::ostream& out, bool clearScreen) {
    while (true) {
        if (clearScreen) out << "\x1B[2J\x1B[H";
        app_.render(out);
        out << std::flush;
        std::string line;
        if (!std::getline(in, line)) {
            out << '\n';
            return;
        }
        if (!clearScreen) out << '\n';
        if (!handle(line)) {
            out << "Bye!\n";
            return;
        }
        if (app_.page() == DeliveryApp::Page::Spin && singleCommand(line) == "start" &&
            !app_.spinChoices().empty())
            animateSpin(out, clearScreen);
    }
}

void Kiosk::refreshSpinChoices() {
    std::vector<DeliveryApp::SpinChoice> choices;
    for (const auto& restaurant : app_.data().getFilteredAndSorted()) {
        const Menu menu = menuFor(restaurant.id);
        for (const auto& item : menu.items()) {
            // The budget is what the customer pays, so it includes the delivery fee.
            if (item.soldOut || item.stock == 0 ||
                (app_.spinBudget() >= 0 && item.price + restaurant.deliveryFee > app_.spinBudget()))
                continue;
            bool vegetarian = false;
            for (const auto& tag : item.tags) {
                std::string normalized = tag;
                std::transform(normalized.begin(), normalized.end(), normalized.begin(),
                    [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (normalized == "veg") vegetarian = true;
            }
            if (app_.spinVeg() && !vegetarian) continue;
            choices.push_back({restaurant, item});
        }
    }
    app_.setSpinChoices(std::move(choices));
}

void Kiosk::animateSpin(std::ostream& out, bool clearScreen) {
    const auto& choices = app_.spinChoices();
    const int winner = app_.spinResult();
    if (winner < 0 || choices.empty()) return;
    static std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> pick(0, static_cast<int>(choices.size() - 1));
    for (int frame = 0; frame < 18; ++frame) {
        app_.setSpinResult(frame == 17 ? winner : pick(rng));
        // Without clearing, start each frame on a new line after the last prompt.
        if (clearScreen) out << "\x1B[2J\x1B[H";
        else if (frame > 0) out << '\n';
        app_.render(out);
        out << std::flush;
        std::this_thread::sleep_for(std::chrono::milliseconds(70 + frame * 12));
    }
    if (!clearScreen) out << '\n';
    app_.setMessage("Type the highlighted dish code to add it to your cart.", Style::Success);
}

void Kiosk::handleShowCommand(const std::string& line) {
    std::istringstream input(line);
    std::string command, arg, extra;
    input >> command >> arg;
    try {
        if (arg.empty() || (input >> extra))
            throw std::invalid_argument("Enter show 1 to show 8 items per page, like show 8.");
        const int pageSize = integer(arg, "Enter show 1 to show 8 items per page, like show 8.");
        if (pageSize < 1 || pageSize > 8)
            throw std::invalid_argument("Enter a number from 1 to 8, like show 8.");
        app_.setPageSize(pageSize);
        app_.setMessage("Showing " + std::to_string(pageSize) + " items per page.", Style::Success);
    } catch (const std::exception& e) {
        app_.setMessage(e.what(), Style::Error);
    }
}

void Kiosk::handleRestaurantCommand(const std::string& line) {
    RestaurantData& data = app_.data();
    RestaurantList& table = app_.table();
    std::istringstream input(line);
    std::string command, arg, extra;
    input >> command;
    auto end = [&] {
        if (input >> extra) throw std::invalid_argument("Use help to see how to enter this command.");
    };
    try {
        if (command == "spin") {
            end();
            refreshSpinChoices();
            app_.showPage(DeliveryApp::Page::Spin);
            app_.setMessage("Type start to spin.");
        } else if (command == "resume") {
            end();
            resumeSavedCart();
        } else if (command == "last") {
            end();
            reorderLatest();
        } else if (command == "fav" || command == "favorites") {
            end();
            openFavorites();
        } else if (command == "figures") {
            end();
            app_.showPage(DeliveryApp::Page::Figures);
            app_.setMessage("Press Enter or type b to return to restaurants.");
        } else if (command == "admin") {
            end();
            openAdmin();
        } else if (command == "stats") {
            if (input >> arg) {
                end();
                openStats(integer(arg, "Enter stats or stats ID, like stats 107."));
            } else {
                openStats(std::nullopt);
            }
        } else if (command == "reorder") {
            input >> arg;
            end();
            if (arg.empty()) throw std::invalid_argument("Enter an order ID to reorder, like reorder 107A01.");
            reorderByCode(arg);
        } else if (command == "n" || command == "p") {
            end();
            const auto page = table.getCurrentPage();
            if (command == "n") table.nextPage();
            else table.prevPage();
            app_.setMessage(page != table.getCurrentPage() ? "" :
                command == "n" ? "You're on the last page." : "You're on the first page.");
        } else if (command == "clear") {
            end();
            data.clearFilters();
            table.firstPage();
            app_.setMessage("Filters cleared.", Style::Success);
        } else if (command == "fee") {
            input >> arg;
            end();
            const int fee = integer(arg, "Enter a whole-dollar delivery fee, like fee 30.");
            if (fee < 0) throw std::invalid_argument("Enter a delivery fee of $0 or more.");
            data.setMaxDeliveryFee(fee);
            table.firstPage();
            app_.setMessage("Showing delivery fees up to " + ui::formatPrice(fee) + ".", Style::Success);
        } else if (command == "rating") {
            input >> arg;
            end();
            const int rating = minimumRating(arg);
            data.setMinRating(rating);
            table.firstPage();
            app_.setMessage("Showing ratings of " + ui::formatRating(rating) + " stars and above.",
                            Style::Success);
        } else if (command == "sort") {
            input >> arg;
            end();
            if (arg == "id") data.setSortMode(SortMode::IdAscending);
            else if (arg == "fee") data.setSortMode(SortMode::DeliveryFeeAscending);
            else if (arg == "rating") data.setSortMode(SortMode::RatingDescending);
            else throw std::invalid_argument("Choose sort id, sort fee, or sort rating.");
            table.firstPage();
            app_.setMessage("Sorted by " + std::string(arg == "id" ? "restaurant ID" : arg) + ".",
                            Style::Success);
        } else if (command == "update") {
            // Changing fees and ratings is a merchant action, so it needs the PIN.
            app_.setMessage("update is a merchant command: type admin, enter the PIN, then update ID FEE RATING.",
                            Style::Warning);
        } else if (command == "open" || isInteger(command)) {
            if (command == "open") input >> arg;
            else arg = command;
            end();
            openRestaurant(integer(arg, "Enter a restaurant ID, like open 107."));
        } else {
            throw std::invalid_argument("Unknown command. Type help to see the available commands.");
        }
    } catch (const std::exception& e) {
        app_.setMessage(e.what(), Style::Error);
    }
}

void Kiosk::openHistory() {
    app_.historyList().firstPage();
    app_.showPage(DeliveryApp::Page::History);
    if (app_.history().empty()) {
        app_.setMessage("No orders have been placed yet.");
    } else {
        app_.setMessage("Enter an order ID (e.g. " + app_.history().newest().code +
                        ") to view its items.");
    }
}

void Kiosk::openStats(std::optional<int> restaurantId) {
    if (restaurantId && !app_.data().findById(*restaurantId)) {
        app_.setMessage("Restaurant " + std::to_string(*restaurantId) + " was not found.",
                        Style::Error);
        return;
    }
    app_.statsView().setFilter(restaurantId);
    app_.showPage(DeliveryApp::Page::Stats);
    app_.setMessage("");
}

void Kiosk::openAdmin() {
    app_.showPage(DeliveryApp::Page::Admin);
    if (!app_.adminState().unlocked) {
        app_.setMessage("Enter merchant PIN to unlock.");
    } else if (!app_.adminState().restaurant) {
        app_.setMessage("Enter a restaurant ID (e.g. open 101) to edit its menu.");
    } else {
        app_.setMessage("Use price CODE AMOUNT or soldout CODE to edit.");
    }
}

void Kiosk::openFavorites() {
    app_.showPage(DeliveryApp::Page::Favorites);
    if (app_.history().empty()) {
        app_.setMessage("Place an order first to build your favorites list.");
    } else {
        app_.setMessage("Type 1-" + std::to_string(app_.favoritesView().topFavorites().size()) +
                        " to quick-order, or last to repeat your latest order.");
    }
}

void Kiosk::resumeSavedCart() {
    const auto draft = app_.savedDraft();
    if (!draft) {
        app_.setMessage("No saved cart to resume.", Style::Warning);
        return;
    }
    const auto restaurant = app_.data().findById(draft->restaurantId);
    if (!restaurant) {
        app_.setMessage("Saved restaurant #" + std::to_string(draft->restaurantId) +
                            " is no longer available.",
                        Style::Error);
        return;
    }
    const Menu menu = menuFor(draft->restaurantId);
    app_.session().open(*restaurant, menu, true);
    menuOpenedFromSpin_ = false;
    const CartRestoreResult restored = app_.restoreCartItems(draft->items);
    app_.menuList().firstPage();
    app_.showPage(DeliveryApp::Page::Menu);
    if (restored.skippedReasons.empty()) {
        app_.setMessage("Resumed saved cart (" + std::to_string(restored.restoredLines) +
                            " lines). Continue ordering or type pay.",
                        Style::Success);
    } else {
        app_.setMessage("Resumed " + std::to_string(restored.restoredLines) +
                            " lines; skipped: " + join(restored.skippedReasons, "; ") + ".",
                        Style::Warning);
    }
}

void Kiosk::reorderByCode(const std::string& code) {
    std::string upper = code;
    for (char& ch : upper) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    const OrderRecord* record = app_.history().findByCode(upper);
    if (!record) {
        app_.setMessage("Order " + upper + " was not found.", Style::Error);
        return;
    }
    const auto restaurant = app_.data().findById(record->restaurant.id);
    if (!restaurant) {
        app_.setMessage("Restaurant #" + std::to_string(record->restaurant.id) +
                            " is no longer available.",
                        Style::Error);
        return;
    }
    const Menu menu = menuFor(record->restaurant.id);
    app_.session().open(*restaurant, menu, true);
    menuOpenedFromSpin_ = false;
    const CartRestoreResult restored = app_.restoreCartItems(record->lines);
    app_.menuList().firstPage();
    app_.showPage(DeliveryApp::Page::Menu);
    std::vector<std::string> loadedCodes;
    for (const auto& line : app_.session().cart().lines()) loadedCodes.push_back(line.code);
    const std::string reminder = lowRatingReminder(loadedCodes);
    if (restored.skippedReasons.empty()) {
        app_.setMessage("Loaded order " + record->code +
                            " into your cart. Continue ordering or type pay." + reminder,
                        reminder.empty() ? Style::Success : Style::Warning);
    } else {
        app_.setMessage("Loaded " + std::to_string(restored.restoredLines) +
                            " lines from order " + record->code +
                            "; skipped: " + join(restored.skippedReasons, "; ") + "." + reminder,
                        Style::Warning);
    }
}

void Kiosk::reorderLatest() {
    if (app_.history().empty()) {
        app_.setMessage("No past orders to reorder yet.", Style::Warning);
        return;
    }
    reorderByCode(app_.history().newest().code);
}

void Kiosk::handleHistoryCommand(const std::string& line) {
    std::istringstream input(line);
    std::string command, arg, extra;
    input >> command;
    const bool single = !(input >> arg);
    if (command == "grand" && arg == "total") {
        if (input >> extra) {
            app_.setMessage("Enter grand total to view spending summary.", Style::Error);
        } else {
            app_.showPage(DeliveryApp::Page::GrandTotal);
            app_.setMessage("");
        }
        return;
    }
    if (single && command == "resume") {
        resumeSavedCart();
        return;
    }
    if (single && command == "last") {
        reorderLatest();
        return;
    }
    if (single && (command == "fav" || command == "favorites")) {
        openFavorites();
        return;
    }
    if (command == "stats") {
        try {
            if (single) {
                openStats(std::nullopt);
            } else if (input >> extra) {
                throw std::invalid_argument("Enter stats or stats ID, like stats 107.");
            } else {
                openStats(integer(arg, "Enter stats or stats ID, like stats 107."));
            }
        } catch (const std::exception& e) {
            app_.setMessage(e.what(), Style::Error);
        }
        return;
    }
    if (command == "reorder") {
        if (single || (input >> extra)) {
            app_.setMessage("Enter an order ID to reorder, like reorder 107A01.", Style::Error);
        } else {
            reorderByCode(arg);
        }
        return;
    }
    if (single && command == "b") {
        app_.showPage(beforeHistory_);
        app_.setMessage(beforeHistory_ == DeliveryApp::Page::Menu ? "Back to menu." : "Back to restaurants.");
        return;
    }
    if (single && (command == "n" || command == "p")) {
        HistoryList& list = app_.historyList();
        const auto page = list.getCurrentPage();
        if (command == "n") list.nextPage();
        else list.prevPage();
        app_.setMessage(page != list.getCurrentPage() ? "" :
            command == "n" ? "You're on the last page." : "You're on the first page.");
        return;
    }

    const std::string target = command == "open" ? arg : command;
    const bool invalidSyntax = command == "open" ? (arg.empty() || static_cast<bool>(input >> extra)) : !single;
    if (invalidSyntax) {
        app_.setMessage("Enter an order ID (like 101A01), reorder ID, last, fav, stats, n/p, or b.",
                        Style::Error);
        return;
    }

    std::string upper = target;
    for (char& ch : upper) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
    if (app_.openHistoryOrder(upper)) {
        app_.showPage(DeliveryApp::Page::HistoryDetail);
        app_.setMessage("");
    } else {
        app_.setMessage("Order " + upper + " was not found.", Style::Error);
    }
}

void Kiosk::handleStatsCommand(const std::string& line) {
    std::istringstream input(line);
    std::string command, arg, extra;
    input >> command;
    if (command.empty() || (command == "b" && !(input >> extra))) {
        app_.showPage(DeliveryApp::Page::Restaurants);
        app_.setMessage("");
        return;
    }
    auto end = [&] {
        if (input >> extra) throw std::invalid_argument("Use help to see how to enter this command.");
    };
    try {
        if (command == "all") {
            end();
            openStats(std::nullopt);
            app_.setMessage("Showing sales across all restaurants.", Style::Success);
        } else if (command == "stats") {
            if (input >> arg) {
                end();
                openStats(integer(arg, "Enter stats or stats ID, like stats 107."));
            } else {
                openStats(std::nullopt);
            }
        } else if (command == "export") {
            end();
            const std::string path = app_.exportSalesReport();
            app_.setMessage("Exported sales report to " + path + ".", Style::Success);
        } else if (command == "history") {
            end();
            openHistory();
        } else {
            throw std::invalid_argument(
                "Type stats ID, all, export, history, or b to go back.");
        }
    } catch (const std::exception& e) {
        app_.setMessage(e.what(), Style::Error);
    }
}

void Kiosk::handleAdminCommand(const std::string& line) {
    AdminState& state = app_.adminState();
    std::istringstream input(line);
    std::string rawCmd, arg1, arg2, extra;
    input >> rawCmd;
    const std::string command = lowercase(rawCmd);

    if (!state.unlocked) {
        if (command.empty() || (command == "b" && !(input >> arg1))) {
            app_.showPage(DeliveryApp::Page::Restaurants);
            app_.setMessage("Back to restaurants.");
            return;
        }
        if (rawCmd == app_.adminPin() && !(input >> arg1)) {
            state.unlocked = true;
            state.restaurant.reset();
            state.menu = Menu{};
            app_.setMessage("Admin mode unlocked. Enter a restaurant ID (e.g. open 101).",
                            Style::Success);
        } else {
            app_.setMessage("Incorrect PIN. Try again or type b to cancel.", Style::Error);
        }
        return;
    }

    if (command.empty()) return;
    if (command == "lock" && !(input >> arg1)) {
        state.unlocked = false;
        state.restaurant.reset();
        state.menu = Menu{};
        app_.showPage(DeliveryApp::Page::Restaurants);
        app_.setMessage("Admin mode locked.", Style::Success);
        return;
    }
    if (command == "b" && !(input >> arg1)) {
        if (state.restaurant) {
            state.restaurant.reset();
            state.menu = Menu{};
            app_.setMessage("Select a restaurant ID (e.g. open 101) or type b to exit.");
        } else {
            // Lock on the way out, so the next person at the kiosk needs the PIN.
            state.unlocked = false;
            app_.showPage(DeliveryApp::Page::Restaurants);
            app_.setMessage("Admin mode locked. Back to restaurants.");
        }
        return;
    }

    try {
        if (command == "update") {
            constexpr auto hint = "Enter update ID FEE RATING, using a whole-number fee and rating.";
            std::string feeArg, ratingArg;
            if (!(input >> arg1 >> feeArg >> ratingArg) || (input >> extra)) {
                throw std::invalid_argument(hint);
            }
            const int id = integer(arg1, hint);
            const int fee = integer(feeArg, hint);
            const int rating = integer(ratingArg, hint);
            if (fee < 0 || rating < 0 || rating > 50)
                throw std::invalid_argument("Use a fee of $0 or more and a rating from 0 to 50.");
            if (app_.data().updateRestaurant(id, fee, rating)) {
                app_.table().firstPage();
                if (state.restaurant && state.restaurant->id == id) {
                    state.restaurant = app_.data().findById(id);
                }
                app_.setMessage("Updated restaurant " + std::to_string(id) + ".", Style::Success);
            } else {
                app_.setMessage("Restaurant " + std::to_string(id) + " was not found.", Style::Error);
            }
            return;
        }
        if (command == "open" || isInteger(command)) {
            if (command == "open") input >> arg1;
            else arg1 = command;
            if (arg1.empty() || (input >> extra)) {
                throw std::invalid_argument("Enter open ID, like open 101.");
            }
            const int id = integer(arg1, "Enter a restaurant ID, like open 101.");
            const auto found = app_.data().findById(id);
            if (!found) {
                app_.setMessage("Restaurant " + std::to_string(id) + " was not found.", Style::Error);
                return;
            }
            state.restaurant = *found;
            state.menu = baseMenuFor(id);
            app_.setMessage("Editing #" + std::to_string(id) + " " + found->name +
                                ". Use price, soldout, restock, setstock or additem.",
                            Style::Success);
            return;
        }

        if (!state.restaurant) {
            app_.setMessage("Select a restaurant first (e.g. open 101), or type lock / b.",
                            Style::Warning);
            return;
        }

        if (command == "price") {
            input >> arg1 >> arg2;
            if (arg1.empty() || arg2.empty() || (input >> extra)) {
                throw std::invalid_argument("Enter price CODE AMOUNT, like price A1 50.");
            }
            const int newPrice = integer(arg2, "Price must be a whole number, like price A1 50.");
            if (newPrice < 0) throw std::invalid_argument("Price must be $0 or more.");
            const std::string target = normalizeItemCode(arg1);
            std::vector<MenuItem> items = state.menu.items();
            bool updated = false;
            std::string dishName;
            for (auto& item : items) {
                if (item.code == target) {
                    item.price = newPrice;
                    dishName = item.name;
                    updated = true;
                    break;
                }
            }
            if (!updated) {
                app_.setMessage("Dish " + target + " was not found on this menu.", Style::Error);
                return;
            }
            Menu updatedMenu(items);
            storeMenu(state.restaurant->id, updatedMenu);
            state.menu = std::move(updatedMenu);
            app_.setMessage("Updated " + target + " (" + dishName + ") price to " +
                                ui::formatPrice(newPrice) + ".",
                            Style::Success);
        } else if (command == "restock" || command == "setstock") {
            input >> arg1 >> arg2;
            if (arg1.empty() || arg2.empty() || (input >> extra))
                throw std::invalid_argument("Use restock CODE QTY or setstock CODE QTY.");
            const int quantity = integer(arg2, "Stock must be a whole number.");
            if (quantity < (command == "restock" ? 1 : 0) || quantity > MenuItem::kMaxStock)
                throw std::invalid_argument("Invalid stock quantity.");
            auto items = state.menu.items();
            const auto target = normalizeItemCode(arg1);
            auto it = std::find_if(items.begin(), items.end(), [&](const MenuItem& item) {
                return item.code == target;
            });
            if (it == items.end()) throw std::invalid_argument("Dish " + target + " was not found.");
            if (command == "restock" && quantity > MenuItem::kMaxStock - it->stock)
                throw std::invalid_argument("Stock exceeds 999999.");
            it->stock = command == "restock" ? it->stock + quantity : quantity;
            it->soldOut = it->stock == 0;
            const std::string message = target + " stock: " + std::to_string(it->stock);
            Menu updatedMenu(items);
            storeMenu(state.restaurant->id, updatedMenu);
            state.menu = std::move(updatedMenu);
            app_.setMessage(message, Style::Success);
        } else if (command == "additem") {
            std::string price, stock, category, name;
            if (!(input >> arg1 >> price >> stock >> std::quoted(category) >> std::quoted(name)) ||
                (input >> extra) || category.empty() || name.empty())
                throw std::invalid_argument("Use additem CODE PRICE QTY \"CATEGORY\" \"NAME\".");
            const auto code = normalizeItemCode(arg1);
            for (const auto& deal : dealsFor(state.restaurant->id))
                if (normalizeItemCode(deal.code) == code)
                    throw std::invalid_argument("Code is reserved for a set meal.");
            const int amount = integer(price, "Price must be a whole number.");
            const int quantity = integer(stock, "Stock must be a whole number.");
            auto items = state.menu.items();
            items.push_back(MenuItem{code, category, name, amount, quantity == 0, {}, quantity});
            Menu updatedMenu(items);
            storeMenu(state.restaurant->id, updatedMenu);
            state.menu = std::move(updatedMenu);
            app_.setMessage("Added new dish " + code + ".", Style::Success);
        } else if (command == "soldout" || command == "stock") {
            input >> arg1;
            if (arg1.empty() || (input >> extra)) {
                throw std::invalid_argument("Enter soldout CODE, like soldout A1.");
            }
            const std::string target = normalizeItemCode(arg1);
            std::vector<MenuItem> items = state.menu.items();
            bool updated = false;
            bool nowSoldOut = false;
            std::string dishName;
            for (auto& item : items) {
                if (item.code == target) {
                    if ((item.soldOut || item.stock == 0) && item.stock == 0)
                        throw std::invalid_argument("Use restock to replenish an empty dish.");
                    item.soldOut = !item.soldOut;
                    nowSoldOut = item.soldOut;
                    dishName = item.name;
                    updated = true;
                    break;
                }
            }
            if (!updated) {
                app_.setMessage("Dish " + target + " was not found on this menu.", Style::Error);
                return;
            }
            Menu updatedMenu(items);
            storeMenu(state.restaurant->id, updatedMenu);
            state.menu = std::move(updatedMenu);
            app_.setMessage(target + " (" + dishName + ") marked as " +
                                std::string(nowSoldOut ? "SOLD OUT" : "IN STOCK") + ".",
                            Style::Success);
        } else {
            throw std::invalid_argument(
                "Use price, soldout, restock, setstock, additem, update, open, lock, or b.");
        }
    } catch (const std::exception& e) {
        app_.setMessage(e.what(), Style::Error);
    }
}

void Kiosk::handleFavoritesCommand(const std::string& line) {
    std::istringstream input(line);
    std::string command, arg, extra;
    input >> command;
    if (command.empty() || (command == "b" && !(input >> extra))) {
        app_.showPage(DeliveryApp::Page::Restaurants);
        app_.setMessage("");
        return;
    }
    if (command == "last" && !(input >> extra)) {
        reorderLatest();
        return;
    }
    if (command == "history" && !(input >> extra)) {
        openHistory();
        return;
    }

    try {
        std::string pickToken = command;
        if (command == "order") {
            input >> pickToken;
        }
        if (pickToken.empty() || (input >> extra) || !isInteger(pickToken)) {
            throw std::invalid_argument("Type 1..5 to quick-order a favorite, last, or b to go back.");
        }
        const auto favs = app_.favoritesView().topFavorites();
        if (favs.empty()) {
            app_.setMessage("No favorite dishes yet.", Style::Warning);
            return;
        }
        const int idx = integer(pickToken, "Enter a number from 1 to 5.");
        if (idx < 1 || static_cast<std::size_t>(idx) > favs.size()) {
            throw std::invalid_argument("Choose a number from 1 to " + std::to_string(favs.size()) + ".");
        }
        const auto& chosen = favs[static_cast<std::size_t>(idx - 1)];
        const auto restaurant = app_.data().findById(chosen.restaurantId);
        if (!restaurant) {
            app_.setMessage("Restaurant #" + std::to_string(chosen.restaurantId) +
                                " is no longer available.",
                            Style::Error);
            return;
        }
        const Menu menu = menuFor(chosen.restaurantId);
        app_.session().open(*restaurant, menu, true);
        menuOpenedFromSpin_ = false;
        const CartRestoreResult restored = app_.restoreCartItems(
            {CartLine{chosen.code, chosen.name, 0, 1, "", ""}});
        app_.menuList().firstPage();
        app_.showPage(DeliveryApp::Page::Menu);
        if (restored.restoredLines > 0) {
            app_.setMessage("Quick-ordered favorite: 1" + std::string(ui::kTimes) + chosen.name +
                                " (" + chosen.code + "). Add more or type pay.",
                            Style::Success);
        } else {
            app_.setMessage("Could not add " + chosen.code + ": " +
                                join(restored.skippedReasons, "; ") + ".",
                            Style::Warning);
        }
    } catch (const std::exception& e) {
        app_.setMessage(e.what(), Style::Error);
    }
}

void Kiosk::listCoupons() {
    const auto& list = app_.coupons();
    if (list.empty()) {
        app_.setMessage("No coupons are available right now.", Style::Warning);
        return;
    }
    std::vector<std::string> parts;
    for (const auto& c : list) {
        parts.push_back(c.code + " (" + c.description + ")");
    }
    app_.setMessage("Coupons: " + join(parts, "; ") + ". Type coupon CODE to apply.", Style::Success);
}

void Kiosk::handleCouponCommand(const std::string& line) {
    std::istringstream input(line);
    std::string command, codeArg, extra;
    input >> command >> codeArg;
    if (codeArg.empty() || (input >> extra)) {
        app_.setMessage("Use coupon CODE (e.g. coupon PANDA50), coupon clear, or coupons.",
                        Style::Error);
        return;
    }
    if (lowercase(codeArg) == "clear" || lowercase(codeArg) == "none") {
        if (!app_.session().coupon()) {
            app_.setMessage("No coupon is currently applied.", Style::Warning);
        } else {
            app_.session().clearCoupon();
            app_.setMessage("Coupon removed.", Style::Success);
        }
        return;
    }
    const Coupon* found = coupons::findCoupon(app_.coupons(), codeArg);
    if (!found) {
        app_.setMessage("Unknown coupon '" + coupons::normalizeCode(codeArg) +
                            "'. Type coupons to see valid codes.",
                        Style::Error);
        return;
    }
    try {
        const CouponDiscount disc = coupons::evaluateCoupon(
            *found, app_.session().cart().total(), app_.session().restaurant().deliveryFee);
        app_.session().setCoupon(*found);
        app_.setMessage("Applied coupon " + found->code + " (-" +
                            ui::formatPrice(disc.totalSaved()) + ").",
                        Style::Success);
    } catch (const std::invalid_argument& e) {
        app_.setMessage(e.what(), Style::Warning);
    }
}

void Kiosk::openRestaurant(int id, bool preserveCart) {
    const auto restaurant = app_.data().findById(id);
    if (!restaurant) {
        app_.setMessage("Restaurant " + std::to_string(id) + " was not found.", Style::Error);
        return;
    }
    const Menu menu = menuFor(id);
    app_.session().open(*restaurant, menu, !preserveCart || !app_.session().isOpen() ||
                        app_.session().restaurant().id != id);
    menuOpenedFromSpin_ = preserveCart;
    app_.menuList().firstPage();
    app_.showPage(DeliveryApp::Page::Menu);
    if (menu.empty()) {
        app_.setMessage("This restaurant has no menu yet. Type b to go back.", Style::Warning);
    } else if (const OrderRecord* last = app_.history().findLatestByRestaurantId(id);
               last && (!last->lines.empty() || last->roseFee > 0)) {
        app_.setMessage(lastOrderReminder(*last), Style::Warning);
    } else {
        app_.setMessage("Choose an item by typing its code.");
    }
}

void Kiosk::handleMenuCommand(const std::string& line, const std::string& command, bool single) {
    OrderSession& session = app_.session();
    if (single && command == "b") {
        if (menuOpenedFromSpin_) {
            menuOpenedFromSpin_ = false;
            app_.showPage(DeliveryApp::Page::Spin);
            app_.setMessage("Back to spin. Your cart is saved.");
        } else {
            const bool hadItems = !session.cart().empty();
            if (hadItems && !leaveConfirmed_) {
                leaveRequested_ = true;
                const int count = session.cart().itemCount();
                app_.setMessage("Leaving clears your cart (" + std::to_string(count) +
                                    (count == 1 ? " item" : " items") +
                                    "). Type b again to leave, or pay to check out.",
                                Style::Warning);
                return;
            }
            app_.discardDraft();
            session.close();
            app_.showPage(DeliveryApp::Page::Restaurants);
            app_.setMessage(hadItems ? "Cart cleared. Back to restaurants." : "Back to restaurants.");
        }
    } else if (single && (command == "n" || command == "p")) {
        const bool forward = command == "n";
        app_.setMessage(app_.menuList().turnPage(forward) ? "" :
                        forward ? "You're on the last menu page." : "You're on the first menu page.");
    } else if (single && command == "u") {
        if (session.cart().undo()) {
            app_.persistDraft();
            app_.setMessage("Undid the last add.", Style::Success);
        } else {
            app_.setMessage("There is nothing to undo.", Style::Error);
        }
    } else if (single && command == "again") {
        const OrderRecord* last = app_.history().findLatestByRestaurantId(session.restaurant().id);
        if (!last || last->lines.empty()) {
            app_.setMessage("No previous order at this restaurant yet.", Style::Error);
            return;
        }
        std::vector<std::string> added;
        std::vector<std::string> addedCodes;
        std::vector<std::string> problems;
        for (const auto& prev : last->lines) {
            const MenuItem* item = session.menu().find(prev.code);
            if (!item) {
                problems.push_back("No item " + prev.code + ".");
                continue;
            }
            try {
                session.cart().add(*item, prev.quantity, prev.note, &session.menu());
                std::string entry = std::to_string(prev.quantity) + ui::kTimes + item->name;
                if (!prev.note.empty()) entry += " (#" + prev.note + ")";
                added.push_back(std::move(entry));
                addedCodes.push_back(item->code);
            } catch (const std::invalid_argument& e) {
                problems.push_back(std::string(e.what()) + ".");
            }
        }
        if (!added.empty()) app_.persistDraft();
        const std::string additions = added.empty()
            ? ""
            : "Added last order (" + last->code + "): " + join(added, ", ") + ".";
        const std::string reminder = lowRatingReminder(addedCodes);
        if (problems.empty() && !added.empty()) {
            app_.setMessage(additions + reminder, reminder.empty() ? Style::Success : Style::Warning);
        } else if (!problems.empty()) {
            app_.setMessage(added.empty() ? join(problems, " ")
                                          : additions + " " + join(problems, " ") + reminder,
                            added.empty() ? Style::Error : Style::Warning);
        } else {
            app_.setMessage("No previous order at this restaurant yet.", Style::Error);
        }
    } else if (single && command == "pay") {
        if (session.cart().empty()) {
            app_.setMessage("Add an item before checking out.", Style::Error);
        } else {
            beforeCheckout_ = DeliveryApp::Page::Menu;
            app_.showPage(DeliveryApp::Page::Checkout);
            app_.setMessage("Would you like to add a rose ($" + std::to_string(DeliveryApp::kRosePrice) + ") to your delivery?");
        }
    } else if (single && command == "qr") {
        if (session.menu().empty()) {
            app_.setMessage("There is no menu to show on your phone yet.");
            return;
        }
        try {
            app_.showPhoneMenu();
        } catch (const std::length_error&) {
            app_.setMessage("This menu is too large to show as a QR code on this screen.", Style::Error);
        }
    } else if (single && command == "coupons") {
        listCoupons();
    } else if (command == "coupon") {
        handleCouponCommand(line);
    } else if (command == "combo") {
        recommendCombo(line);
    } else {
        addOrderLine(line);
    }
}

Menu Kiosk::baseMenuFor(int id) const {
    const auto it = editedMenus_.find(id);
    return it == editedMenus_.end() ? loadMenu_(id) : it->second;
}

void Kiosk::storeMenu(int id, const Menu& menu) {
    if (saveMenu_) saveMenu_(id, menu);
    else editedMenus_[id] = menu;
}

void Kiosk::checkout(bool addRose) {
    auto& session = app_.session();
    try {
        const int id = session.restaurant().id;
        const Menu original = baseMenuFor(id);
        const auto deals = dealsFor(id);
        const Menu current = withDeals(original, deals);
        // Revalidate every line against the latest stock, shared by individual dishes and sets.
        Cart verified;
        for (const auto& line : session.cart().lines()) {
            const auto* dish = current.find(line.code);
            if (!dish) throw std::invalid_argument(line.code + " is no longer on the menu");
            verified.add(*dish, line.quantity, line.note, &current);
        }
        auto items = original.items();
        for (auto& item : items)
            item.stock -= static_cast<int>(verified.stockUsed(item.code, current));
        const Menu updated(items);
        storeMenu(id, updated);
        try {
            app_.checkout(addRose);
        } catch (...) {
            // Best-effort rollback if order persistence fails.
            storeMenu(id, original);
            throw;
        }
        session.open(session.restaurant(),
                     withDeals(translateMenu(id, updated, app_.language()), deals), false);
        app_.setMessage("Your order is confirmed.", Style::Success);
    } catch (const std::exception& e) {
        // Return to the cart's page so the user can fix it instead of
        // staying on the rose prompt.
        app_.showPage(beforeCheckout_);
        app_.setMessage(e.what(), Style::Error);
    }
}

Menu Kiosk::menuFor(int id) const {
    return withDeals(translateMenu(id, baseMenuFor(id), app_.language()), dealsFor(id));
}

std::vector<Deal> Kiosk::dealsFor(int id) const {
    return loadDeals_ ? loadDeals_(id) : std::vector<Deal>{};
}

void Kiosk::switchLanguage(const std::string& line) {
    std::istringstream input(line);
    std::string command, code, extra;
    input >> command >> code;
    Language chosen = app_.language();
    if (code.empty() || (input >> extra)) {
        app_.setMessage("Use: lang zh|en|ja|ko|de|es|th|vi|id", Style::Error);
        return;
    }
    if (!parseLanguageCode(code, chosen)) {
        app_.setMessage("Unknown language. Try: zh, en, ja, ko, de, es, th, vi, id", Style::Error);
        return;
    }
    app_.setLanguage(chosen);
    if (app_.session().isOpen()) {
        // Reload the open menu in the new language; the cart stays as it is.
        const Restaurant restaurant = app_.session().restaurant();
        app_.session().open(restaurant, menuFor(restaurant.id), false);
        app_.menuList().firstPage();
    }
    if (app_.page() == DeliveryApp::Page::Spin) refreshSpinChoices();
    app_.setMessage("Language switched to: " + languageCode(chosen), Style::Success);
}

void Kiosk::recommendCombo(const std::string& line) {
    constexpr auto hint =
        "Enter combo AMOUNT, optionally with for PEOPLE, veg or mild, like combo 300 for 2 veg.";
    std::istringstream input(line);
    std::string command, amount, word;
    input >> command >> amount;
    try {
        const int budget = integer(amount, hint);
        BudgetFilter filter;
        int people = 1;
        while (input >> word) {
            word = lowercase(word);
            if (word == "veg") {
                filter.vegetarianOnly = true;
            } else if (word == "mild") {
                filter.noSpicy = true;
            } else if (word == "for" && input >> word) {
                people = integer(word, hint);
            } else {
                throw std::invalid_argument(hint);
            }
        }
        if (budget < 0 || budget > kMaxBudget)
            throw std::invalid_argument("Enter a budget from $0 to $" + std::to_string(kMaxBudget) + ".");
        const OrderSession& session = app_.session();
        // The budget is what the customer pays, so the delivery fee comes out of it first.
        const int fee = session.restaurant().deliveryFee;
        const std::string group = people > 1 ? " for " + std::to_string(people) : "";
        const std::string within = ui::formatPrice(budget) + group +
                                   (fee > 0 ? " with " + ui::formatPrice(fee) + " delivery" : "");
        if (budget <= fee && fee > 0) {
            app_.setMessage("Delivery here is " + ui::formatPrice(fee) + ", so " + ui::formatPrice(budget) +
                                " leaves nothing for food.",
                            Style::Warning);
            return;
        }
        const auto pick = recommendWithinBudget(session.menu(), budget - fee, filter,
                                                dealsFor(session.restaurant().id), people);
        if (!pick) {
            app_.setMessage("Nothing on this menu fits " + within + ".", Style::Warning);
            return;
        }
        std::string message = "Within " + within + ": " + pick->orderCode() + " (" +
                              ui::formatPrice(pick->total) +
                              (fee > 0 ? " + " + ui::formatPrice(fee) + " = " + ui::formatPrice(pick->total + fee)
                                       : "");
        if (pick->saved() > 0)
            message += ", worth " + ui::formatPrice(pick->value) + ", you save " +
                       ui::formatPrice(pick->saved());
        message += ").";
        if (people > 1) {
            for (std::size_t p = 0; p < pick->meals.size(); ++p) {
                std::string meal;
                for (const MenuItem* item : pick->meals[p]) meal += " " + item->code;
                message += " Person " + std::to_string(p + 1) + ":" + meal + ".";
            }
        }
        app_.setMessage(message + " Type those codes to add them.", Style::Success);
    } catch (const std::invalid_argument& e) {
        app_.setMessage(e.what(), Style::Error);
    }
}

std::string Kiosk::lowRatingReminder(const std::vector<std::string>& codes) const {
    const OrderSession& session = app_.session();
    std::string reminder;
    for (const auto& code : std::set<std::string>(codes.begin(), codes.end())) {
        const auto rating = app_.ratings().find(session.restaurant().id, code);
        const MenuItem* item = session.menu().find(code);
        if (!item || !rating || rating->score > 2) continue;
        reminder += " Reminder: you rated " + item->name + " [" + ItemRatingStore::badge(rating->score) + "]";
        if (!rating->note.empty()) reminder += " (" + rating->note + ")";
        reminder += ".";
    }
    return reminder;
}

void Kiosk::addOrderLine(const std::string& line) {
    OrderSession& session = app_.session();
    const OrderParseResult parsed = parseOrderCode(line);
    std::vector<std::string> added;
    std::vector<std::string> addedCodes;
    std::vector<std::string> problems;
    for (const auto& request : parsed.requests) {
        const MenuItem* item = session.menu().find(request.code);
        if (!item) {
            std::string problem = "No item " + request.code + ".";
            if (const auto suggestion = nearbyCode(session.menu(), request.code))
                problem += " Did you mean " + *suggestion + "?";
            problems.push_back(std::move(problem));
            continue;
        }
        try {
            session.cart().add(*item, request.quantity, request.note, &session.menu());
            added.push_back(std::to_string(request.quantity) + ui::kTimes + item->name);
            addedCodes.push_back(item->code);
        } catch (const std::invalid_argument& e) {
            problems.push_back(std::string(e.what()) + ".");
        }
    }
    for (const auto& error : parsed.errors)
        problems.push_back(error.message + ": '" + error.token + "'.");

    if (!added.empty()) app_.persistDraft();

    const std::string reminder = lowRatingReminder(addedCodes);
    const std::string additions = added.empty() ? "" : "Added " + join(added, ", ") + ".";
    if (problems.empty() && !added.empty()) {
        app_.setMessage(additions + reminder, reminder.empty() ? Style::Success : Style::Warning);
    } else if (!problems.empty()) {
        app_.setMessage(added.empty() ? join(problems, " ")
                                      : additions + " " + join(problems, " ") + reminder,
                        added.empty() ? Style::Error : Style::Warning);
    } else {
        app_.setMessage("Type item codes to order, like A1x2 B1.", Style::Error);
    }
}
