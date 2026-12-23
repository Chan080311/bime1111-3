#include "Order/ItemRating.h"
#include "Order/OrderCode.h"
#include "Util/Csv.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <system_error>

void ItemRatingStore::set(ItemRating rating) {
    if (rating.score < 1 || rating.score > 5) {
        throw std::invalid_argument("Rating score must be between 1 and 5.");
    }
    rating.code = normalizeItemCode(rating.code);
    const std::pair<int, std::string> key{rating.restaurantId, rating.code};
    ratings_[key] = std::move(rating);
}

std::optional<ItemRating> ItemRatingStore::find(int restaurantId, std::string_view code) const {
    const auto it = ratings_.find({restaurantId, normalizeItemCode(code)});
    if (it == ratings_.end()) return std::nullopt;
    return it->second;
}

std::string ItemRatingStore::badge(int score) {
    if (score >= 4) return "BUY " + std::to_string(score) + "*";
    if (score == 3) return "OK " + std::to_string(score) + "*";
    return "SKIP " + std::to_string(score) + "*";
}

void ItemRatingStore::loadCsv(const std::string& path) {
    std::ifstream in(path);
    if (!in) return;
    std::string line;
    if (!std::getline(in, line)) return;  // header
    while (std::getline(in, line)) {
        if (line.empty()) continue;
        try {
            const auto cols = csv::splitLine(line);
            if (cols.size() < 4) continue;
            ItemRating r;
            r.restaurantId = csv::parseInt(cols[0], "restaurant_id");
            r.code = normalizeItemCode(cols[1]);
            r.name = cols[2];
            r.score = csv::parseInt(cols[3], "score");
            r.note = cols.size() >= 5 ? cols[4] : "";
            if (r.score >= 1 && r.score <= 5) {
                ratings_[{r.restaurantId, r.code}] = std::move(r);
            }
        } catch (const std::exception&) {
            // Skip malformed CSV line.
        }
    }
}

void ItemRatingStore::saveCsv(const std::string& path) const {
    const auto folder = std::filesystem::path(path).parent_path();
    std::error_code ignored;  // A folder that cannot be made fails the open below.
    if (!folder.empty()) std::filesystem::create_directories(folder, ignored);
    std::ofstream out(path, std::ios::trunc);
    if (!out) throw std::runtime_error("Cannot write " + path);
    out << "restaurant_id,code,name,score,note\n";
    for (const auto& [key, r] : ratings_) {
        out << csv::joinLine({std::to_string(r.restaurantId), r.code, r.name,
                              std::to_string(r.score), r.note})
            << '\n';
    }
    out.close();
    if (!out) throw std::runtime_error("Cannot write " + path);
}
