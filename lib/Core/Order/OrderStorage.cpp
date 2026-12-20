#include "Order/OrderStorage.h"
#include "Util/Csv.h"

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
    "restaurant_rating,item_code,item_name,unit_price,quantity,note,line_subtotal";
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

    const std::string ts = currentTimestamp();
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

            if (orderNumber <= 0 || orderCode.empty() || restaurantId <= 0 ||
                deliveryFee < 0 || rating < 0 || rating > 50 ||
                code.empty() || name.empty() || unitPrice < 0 ||
                quantity <= 0 || quantity > Cart::kMaxQuantity ||
                lineSubtotal != unitPrice * quantity) {
                ++result.skippedLines;
                continue;
            }

            CartLine cartLine{code, name, unitPrice, quantity, note, ""};
            const auto found = indexByOrderNumber.find(orderNumber);
            if (found == indexByOrderNumber.end()) {
                OrderRecord record;
                record.number = orderNumber;
                record.code = orderCode;
                record.restaurant = Restaurant{restaurantId, restaurantName, deliveryFee, rating};
                record.deliveryFee = deliveryFee;
                record.total = deliveryFee + cartLine.subtotal();
                record.lines.push_back(std::move(cartLine));
                indexByOrderNumber[orderNumber] = result.orders.size();
                result.orders.push_back(std::move(record));
            } else {
                auto& record = result.orders[found->second];
                record.total += cartLine.subtotal();
                record.lines.push_back(std::move(cartLine));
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
