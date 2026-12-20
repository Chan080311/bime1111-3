#include "Order/ReceiptExport.h"

#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>

namespace {

namespace fs = std::filesystem;

struct ReceiptLabels {
    std::string title = "ELECTRONIC RECEIPT";
    std::string orderCode = "Order Code";
    std::string restaurant = "Restaurant";
    std::string item = "Item";
    std::string qty = "Qty";
    std::string subtotal = "Subtotal";
    std::string deliveryFee = "Delivery Fee";
    std::string total = "Total";
    std::string note = "Note";
    std::string thanks = "Thank you for your order!";
};

std::vector<std::string> splitCsv(const std::string& line) {
    std::vector<std::string> cols;
    std::stringstream ss(line);
    std::string field;
    while (std::getline(ss, field, ',')) {
        cols.push_back(field);
    }
    return cols;
}

ReceiptLabels loadLabels(const std::string& lang, const std::string& labelsPath) {
    ReceiptLabels result;
    std::ifstream in(labelsPath, std::ios::in | std::ios::binary);
    if (!in.is_open()) return result;

    std::string line;
    // Skip header row.
    if (!std::getline(in, line)) return result;

    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const std::vector<std::string> cols = splitCsv(line);
        if (cols.size() >= 11 && cols[0] == lang) {
            result.title = cols[1];
            result.orderCode = cols[2];
            result.restaurant = cols[3];
            result.item = cols[4];
            result.qty = cols[5];
            result.subtotal = cols[6];
            result.deliveryFee = cols[7];
            result.total = cols[8];
            result.note = cols[9];
            result.thanks = cols[10];
            return result;
        }
    }
    return result;
}

std::string timestampText() {
    const std::time_t now = std::time(nullptr);
    const std::tm* local = std::localtime(&now);
    if (!local) return "";
    char buffer[32];
    if (std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", local) == 0) return "";
    return std::string(buffer);
}

}  // namespace

std::string exportReceiptToFile(const Receipt& receipt,
                                Language language,
                                const std::string& outputDir,
                                const std::string& labelsPath) {
    std::error_code ec;
    const fs::path dir(outputDir);
    if (!fs::exists(dir, ec) && !fs::create_directories(dir, ec)) {
        throw std::runtime_error("Cannot create receipts directory.");
    }

    const fs::path filePath = dir / ("receipt_" + receipt.code + ".txt");
    std::ofstream out(filePath, std::ios::out | std::ios::binary);
    if (!out.is_open()) {
        throw std::runtime_error("Cannot write receipt file.");
    }

    const ReceiptLabels lb = loadLabels(languageCode(language), labelsPath);
    const std::string now = timestampText();

    out << "========================================\n";
    out << "  " << lb.title << "\n";
    out << "========================================\n";
    out << lb.orderCode << ": " << receipt.code << "\n";
    out << lb.restaurant << ": " << receipt.restaurant << "\n";
    if (!now.empty()) out << "Time: " << now << "\n";
    out << "----------------------------------------\n";
    out << lb.item << " | " << lb.qty << " | " << lb.subtotal << "\n";
    out << "----------------------------------------\n";

    int itemsSubtotal = 0;
    for (const auto& line : receipt.lines) {
        const int lineTotal = line.subtotal();
        itemsSubtotal += lineTotal;
        out << line.name << "  x" << line.quantity << "  $" << lineTotal << "\n";
        if (!line.note.empty()) {
            out << "  (" << lb.note << ": " << line.note << ")\n";
        }
    }

    out << "----------------------------------------\n";
    out << lb.subtotal << ": $" << itemsSubtotal << "\n";
    out << lb.deliveryFee << ": $" << receipt.deliveryFee << "\n";
    out << lb.total << ": $" << receipt.total << "\n";
    out << "========================================\n";
    out << "  " << lb.thanks << "\n";
    out << "========================================\n";

    out.close();
    return filePath.string();
}