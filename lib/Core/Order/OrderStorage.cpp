#include "Order/OrderStorage.h"
#include "Util/Csv.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

namespace {

constexpr char kOrdersHeader[] =
    "order_number,order_code,timestamp,restaurant_id,restaurant_name,delivery_fee,"
    "restaurant_rating,item_code,item_name,unit_price,quantity,note,line_subtotal,"
    "coupon_code,discount,category,rose_fee,order_note";
constexpr char kDraftHeader[] =
    "restaurant_id,restaurant_name,item_code,item_name,unit_price,quantity,note";

void ensureParentDirectory(const std::filesystem::path& filePath) {
    const auto parent = filePath.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(parent, ec);
    }
}

bool isBlankLine(const std::string& line) {
    for (const char c : line) {
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') return false;
    }
    return true;
}

std::string stripUtf8Bom(const std::string& line) {
    if (line.size() >= 3 &&
        static_cast<unsigned char>(line[0]) == 0xEF &&
        static_cast<unsigned char>(line[1]) == 0xBB &&
        static_cast<unsigned char>(line[2]) == 0xBF) {
        return line.substr(3);
    }
    return line;
}

}  // namespace

int DraftCartSnapshot::itemCount() const {
    int count = 0;
    for (const auto& item : items) count += item.quantity;
    return count;
}

int DraftCartSnapshot::total() const {
    int sum = 0;
    for (const auto& item : items) sum += item.subtotal();
    return sum;
}

namespace storage {

std::string currentTimestamp() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t raw = std::chrono::system_clock::to_time_t(now);
    const std::tm* local = std::localtime(&raw);
    if (!local) return "1970-01-01 00:00:00";
    std::ostringstream out;
    out << std::put_time(local, "%Y-%m-%d %H:%M:%S");
    return out.str();
}

void appendOrder(const std::string& path, const OrderRecord& record) {
    if (path.empty() || record.lines.empty()) return;

    const std::filesystem::path filePath(path);
    ensureParentDirectory(filePath);

    std::error_code ec;
    const bool needsHeader =
        !std::filesystem::exists(filePath, ec) || std::filesystem::file_size(filePath, ec) == 0;

    std::ofstream out(filePath, std::ios::binary | std::ios::app);
    if (!out) throw std::runtime_error("Cannot open order journal for writing: " + path);

    if (needsHeader) out << kOrdersHeader << '\n';

    const std::string ts = record.timestamp.empty() ? currentTimestamp() : record.timestamp;
    for (const auto& item : record.lines) {
        out << csv::joinLine({
            std::to_string(record.number),
            record.code,
            ts,
            std::to_string(record.restaurant.id),
            record.restaurant.name,
            std::to_string(record.deliveryFee),
            std::to_string(record.restaurant.rating),
            item.code,
            item.name,
            std::to_string(item.unitPrice),
            std::to_string(item.quantity),
            item.note,
            std::to_string(item.subtotal()),
            record.couponCode,
            std::to_string(record.discount),
            item.category,
            std::to_string(record.roseFee),
            record.note,
        }) << '\n';
    }
    out.flush();
    if (!out) throw std::runtime_error("Failed writing order journal: " + path);
}

OrderLoadResult loadOrders(const std::string& path) {
    OrderLoadResult result;
    if (path.empty()) return result;

    std::ifstream in(path, std::ios::binary);
    if (!in) return result;

    std::unordered_map<int, std::size_t> indexByOrderNumber;
    std::string rawLine;
    bool sawFirstNonBlank = false;
    while (std::getline(in, rawLine)) {
        if (isBlankLine(rawLine)) continue;
        std::string line = sawFirstNonBlank ? rawLine : stripUtf8Bom(rawLine);
        if (!sawFirstNonBlank) {
            sawFirstNonBlank = true;
            if (line.rfind("order_number,", 0) == 0) continue;
        }
        try {
            const auto fields = csv::splitLine(line);
            if (fields.size() < 13) {
                ++result.skippedLines;
                continue;
            }
            const int orderNumber = csv::parseInt(fields[0], "order_number");
            const std::string& orderCode = fields[1];
            const std::string& timestamp = fields[2];
            const int restaurantId = csv::parseInt(fields[3], "restaurant_id");
            const std::string& restaurantName = fields[4];
            const int deliveryFee = csv::parseInt(fields[5], "delivery_fee");
            const int rating = csv::parseInt(fields[6], "restaurant_rating");
            const std::string& code = fields[7];
            const std::string& name = fields[8];
            const int unitPrice = csv::parseInt(fields[9], "unit_price");
            const int quantity = csv::parseInt(fields[10], "quantity");
            const std::string& note = fields[11];
            const int lineSubtotal = csv::parseInt(fields[12], "line_subtotal");

            std::string couponCode;
            int discount = 0;
            if (fields.size() >= 15) {
                couponCode = fields[13];
                if (!fields[14].empty()) {
                    discount = csv::parseInt(fields[14], "discount");
                }
            }
            // Journals written before these columns existed load without them.
            std::string category;
            int roseFee = 0;
            std::string orderNote;
            if (fields.size() >= 18) {
                category = fields[15];
                if (!fields[16].empty()) roseFee = csv::parseInt(fields[16], "rose_fee");
                orderNote = fields[17];
            }

            if (orderNumber <= 0 || orderCode.empty() || restaurantId <= 0 ||
                deliveryFee < 0 || rating < 0 || rating > 50 ||
                code.empty() || name.empty() || unitPrice < 0 ||
                quantity <= 0 || quantity > Cart::kMaxQuantity ||
                lineSubtotal != unitPrice * quantity || discount < 0 || roseFee < 0) {
                ++result.skippedLines;
                continue;
            }

            CartLine cartLine{code, name, unitPrice, quantity, note, category};
            const auto found = indexByOrderNumber.find(orderNumber);
            if (found == indexByOrderNumber.end()) {
                OrderRecord record;
                record.number = orderNumber;
                record.code = orderCode;
                record.timestamp = timestamp;
                record.restaurant = Restaurant{restaurantId, restaurantName, deliveryFee, rating};
                record.deliveryFee = deliveryFee;
                record.couponCode = couponCode;
                record.discount = discount;
                record.roseFee = roseFee;
                record.note = orderNote;
                record.total = std::max(0, deliveryFee + roseFee + cartLine.subtotal() - discount);
                record.lines.push_back(std::move(cartLine));
                indexByOrderNumber[orderNumber] = result.orders.size();
                result.orders.push_back(std::move(record));
            } else {
                auto& record = result.orders[found->second];
                record.lines.push_back(std::move(cartLine));
                int subtotal = 0;
                for (const auto& l : record.lines) subtotal += l.subtotal();
                record.total = std::max(0, record.deliveryFee + record.roseFee + subtotal - record.discount);
            }
        } catch (const std::exception&) {
            ++result.skippedLines;
        }
    }
    return result;
}

int nextOrderNumber(const std::vector<OrderRecord>& orders) {
    int highest = 0;
    for (const auto& order : orders) {
        if (order.number > highest) highest = order.number;
    }
    return highest + 1;
}

int seedDemoOrders(const std::string& path) {
    if (path.empty()) throw std::runtime_error("Order journal path is empty");
    const std::filesystem::path filePath(path);
    ensureParentDirectory(filePath);
    std::error_code ignored;
    std::filesystem::remove(filePath, ignored);

    const Restaurant r101{101, "Morning Lane", 20, 42};
    const Restaurant r102{102, "Sushi Hut", 50, 48};
    const Restaurant r103{103, "Beef Noodle", 30, 45};
    const Restaurant r107{107, "Rice Kitchen", 25, 39};
    const Restaurant r108{108, "Curry House", 40, 43};

    // The dishes' categories, spelled as in data/menus/ so that new orders join them.
    const std::string kBreakfast = "\xE6\x97\xA9\xE9\xA4\x90 Breakfast";
    const std::string kDrinks = "\xE9\xA3\xB2\xE5\x93\x81 Drinks";
    const std::string kSushi = "\xE5\xA3\xBD\xE5\x8F\xB8 Sushi";
    const std::string kSnacks = "\xE5\xB0\x8F\xE9\xA3\x9F Sides";
    const std::string kNoodles = "\xE9\xBA\xB5 Noodles";
    const std::string kDishes = "\xE8\x8F\x9C Sides";
    const std::string kRice = "\xE9\xA3\xAF\xE9\xA1\x9E Rice";
    const std::string kSoup = "\xE6\xB9\xAF\xE5\x93\x81 Soup";
    const std::string kSides = "\xE5\xB0\x8F\xE8\x8F\x9C Sides";
    const std::string kCurry = "Curry rice";
    const std::string kCurryDrinks = "Drinks";

    const std::vector<OrderRecord> demo = {
        {1, makeOrderCode(101, 1), r101,
         {{"A1", "Egg crepe", 45, 2, "less oil", kBreakfast}, {"B1", "Soy milk", 30, 2, "no ice", kDrinks}},
         170, 20, "2026-12-20 08:25:00", "", 0},
        {2, makeOrderCode(101, 2), r101,
         {{"A3", "Radish cake", 45, 2, "", kBreakfast}, {"B3", "Milk tea", 40, 1, "less sugar", kDrinks}},
         130, 20, "2026-12-20 09:10:00", "NTU20", 20},
        {3, makeOrderCode(107, 3), r107,
         {{"A1", "Braised pork rice", 35, 3, "extra sauce", kRice}, {"B1", "Meatball soup", 30, 2, "", kSoup}},
         190, 25, "2026-12-20 12:05:00", "", 0},
        {4, makeOrderCode(108, 4), r108,
         {{"A1", "Chicken curry rice", 120, 2, "less spicy", kCurry}, {"C1", "Black tea", 25, 2, "no ice", kCurryDrinks}},
         280, 40, "2026-12-20 12:35:00", "PANDA50", 50},
        {5, makeOrderCode(103, 5), r103,
         {{"A1", "Beef noodle soup", 180, 1, "extra spicy", kNoodles}, {"B1", "Braised egg", 20, 2, "", kDishes}},
         220, 30, "2026-12-20 13:15:00", "FREESHIP", 30},
        {6, makeOrderCode(101, 6), r101,
         {{"B2", "Black tea", 35, 2, "no ice", kDrinks}, {"A1", "Egg crepe", 45, 1, "", kBreakfast}},
         135, 20, "2026-12-20 15:20:00", "", 0},
        {7, makeOrderCode(102, 7), r102,
         {{"A1", "Salmon sushi", 150, 2, "", kSushi}, {"B3", "Miso soup", 45, 2, "", kSnacks}},
         401, 50, "2026-12-20 18:15:00", "SAVE10", 39},
        {8, makeOrderCode(107, 8), r107,
         {{"A1", "Braised pork rice", 35, 2, "", kRice}, {"A2", "Chicken leg rice", 95, 2, "", kRice},
          {"C1", "Blanched greens", 40, 1, "", kSides}},
         275, 25, "2026-12-20 18:50:00", "PANDA50", 50},
        {9, makeOrderCode(108, 9), r108,
         {{"A2", "Pork cutlet curry", 150, 2, "", kCurry}, {"C2", "Lassi", 55, 2, "no ice", kCurryDrinks}},
         409, 40, "2026-12-20 19:30:00", "SAVE10", 41},
        {10, makeOrderCode(107, 10), r107,
         {{"A1", "Braised pork rice", 35, 2, "no cilantro", kRice}, {"B2", "Miso soup", 25, 1, "", kSoup}},
         100, 25, "2026-12-20 22:40:00", "NTU20", 20},
    };

    for (const auto& order : demo) {
        appendOrder(path, order);
    }
    return static_cast<int>(demo.size());
}

void saveDraft(const std::string& path, const DraftCartSnapshot& draft) {
    if (path.empty()) return;
    if (draft.items.empty() || draft.restaurantId <= 0) {
        clearDraft(path);
        return;
    }

    const std::filesystem::path filePath(path);
    ensureParentDirectory(filePath);
    const std::filesystem::path tempPath = filePath.string() + ".tmp";

    std::ofstream out(tempPath, std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("Cannot open draft cart file for writing: " + path);

    out << kDraftHeader << '\n';
    for (const auto& item : draft.items) {
        out << csv::joinLine({
            std::to_string(draft.restaurantId),
            draft.restaurantName,
            item.code,
            item.name,
            std::to_string(item.unitPrice),
            std::to_string(item.quantity),
            item.note,
        }) << '\n';
    }
    out.flush();
    out.close();
    if (!out) {
        std::error_code ignored;
        std::filesystem::remove(tempPath, ignored);
        throw std::runtime_error("Failed writing draft cart file: " + path);
    }

    std::error_code ec;
    std::filesystem::rename(tempPath, filePath, ec);
    if (ec) {
        std::error_code removeEc;
        std::filesystem::remove(filePath, removeEc);
        ec.clear();
        std::filesystem::rename(tempPath, filePath, ec);
        if (ec) {
            std::error_code ignored;
            std::filesystem::remove(tempPath, ignored);
            throw std::runtime_error("Cannot replace draft cart file: " + path);
        }
    }
}

std::optional<DraftCartSnapshot> loadDraft(const std::string& path) {
    if (path.empty()) return std::nullopt;

    std::ifstream in(path, std::ios::binary);
    if (!in) return std::nullopt;

    DraftCartSnapshot draft;
    std::string rawLine;
    bool sawFirstNonBlank = false;
    while (std::getline(in, rawLine)) {
        if (isBlankLine(rawLine)) continue;
        std::string line = sawFirstNonBlank ? rawLine : stripUtf8Bom(rawLine);
        if (!sawFirstNonBlank) {
            sawFirstNonBlank = true;
            if (line.rfind("restaurant_id,", 0) == 0) continue;
        }
        try {
            const auto fields = csv::splitLine(line);
            if (fields.size() < 7) continue;
            const int restaurantId = csv::parseInt(fields[0], "restaurant_id");
            const std::string& restaurantName = fields[1];
            const std::string& code = fields[2];
            const std::string& name = fields[3];
            const int unitPrice = csv::parseInt(fields[4], "unit_price");
            const int quantity = csv::parseInt(fields[5], "quantity");
            const std::string& note = fields[6];
            if (restaurantId <= 0 || code.empty() || name.empty() ||
                unitPrice < 0 || quantity <= 0 || quantity > Cart::kMaxQuantity) {
                continue;
            }
            if (draft.restaurantId == 0) {
                draft.restaurantId = restaurantId;
                draft.restaurantName = restaurantName;
            } else if (draft.restaurantId != restaurantId) {
                continue;
            }
            draft.items.push_back(CartLine{code, name, unitPrice, quantity, note, ""});
        } catch (const std::exception&) {
            // Skip malformed rows during recovery.
        }
    }
    if (draft.items.empty()) return std::nullopt;
    return draft;
}

void clearDraft(const std::string& path) {
    if (path.empty()) return;
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
}

}  // namespace storage
