#include "Order/ReceiptExport.h"
#include "Util/Csv.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <system_error>
#include <vector>

namespace {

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
    std::string time = "Time";
    std::string discount = "Coupon discount";
    std::string rose = "Rose add-on";
};

ReceiptLabels loadLabels(const std::string& lang, const std::string& labelsPath) {
    std::ifstream in(labelsPath, std::ios::binary);
    std::string line;
    std::getline(in, line);  // Header row.
    while (std::getline(in, line)) {
        const std::vector<std::string> cols = csv::splitLine(line);
        if (cols.size() == 14 && cols[0] == lang) {
            return ReceiptLabels{cols[1], cols[2], cols[3], cols[4], cols[5], cols[6], cols[7],
                                 cols[8], cols[9], cols[10], cols[11], cols[12], cols[13]};
        }
    }
    return ReceiptLabels{};
}

}  // namespace

std::string exportReceiptToFile(const Receipt& receipt,
                                const std::string& timestamp,
                                Language language,
                                const std::string& outputDir,
                                const std::string& labelsPath) {
    const ReceiptLabels labels = loadLabels(languageCode(language), labelsPath);
    std::error_code ignored;  // A folder that cannot be made fails the open below.
    std::filesystem::create_directories(outputDir, ignored);
    const std::string path = outputDir + "/receipt_" + receipt.code + ".txt";
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("Cannot write " + path);

    const std::string heavy = std::string(40, '=') + "\n";
    const std::string light = std::string(40, '-') + "\n";
    out << heavy << "  " << labels.title << "\n" << heavy;
    out << labels.orderCode << ": " << receipt.code << "\n";
    out << labels.restaurant << ": " << receipt.restaurant << "\n";
    if (!timestamp.empty()) out << labels.time << ": " << timestamp << "\n";
    out << light << labels.item << " | " << labels.qty << " | " << labels.subtotal << "\n" << light;

    int itemsSubtotal = 0;
    for (const auto& line : receipt.lines) {
        itemsSubtotal += line.subtotal();
        out << line.name << "  x" << line.quantity << "  $" << line.subtotal() << "\n";
        if (!line.note.empty()) out << "  (" << labels.note << ": " << line.note << ")\n";
    }

    // The same amounts as the receipt page, so the lines add up to the total.
    out << light;
    out << labels.subtotal << ": $" << itemsSubtotal << "\n";
    out << labels.deliveryFee << ": $" << receipt.deliveryFee << "\n";
    if (receipt.discount > 0) {
        out << labels.discount;
        if (!receipt.couponCode.empty()) out << " (" << receipt.couponCode << ")";
        out << ": -$" << receipt.discount << "\n";
    }
    if (receipt.roseFee > 0) out << labels.rose << ": $" << receipt.roseFee << "\n";
    out << labels.total << ": $" << receipt.total << "\n";
    if (!receipt.note.empty()) out << labels.note << ": " << receipt.note << "\n";
    out << heavy << "  " << labels.thanks << "\n" << heavy;

    out.close();
    if (!out) throw std::runtime_error("Cannot write " + path);
    return path;
}
