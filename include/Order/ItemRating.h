#ifndef FOODPANDA_ORDER_ITEMRATING_H
#define FOODPANDA_ORDER_ITEMRATING_H

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

struct ItemRating {
    int restaurantId = 0;
    std::string code;   ///< Dish code, e.g. A1.
    std::string name;   ///< Dish name for reference when reminding.
    int score = 0;      ///< 1..5 stars.
    std::string note;   ///< Optional personal reminder note.
};

/// Stores personal 1..5 dish ratings keyed by (restaurantId, normalizedCode).
class ItemRatingStore {
public:
    /// Inserts or updates a rating. Throws std::invalid_argument if score is outside 1..5.
    void set(ItemRating rating);
    std::optional<ItemRating> find(int restaurantId, std::string_view code) const;
    bool empty() const { return ratings_.empty(); }
    const std::map<std::pair<int, std::string>, ItemRating>& all() const { return ratings_; }

    /// Loads ratings from CSV if the file exists; silently ignores missing file or bad rows.
    void loadCsv(const std::string& path);
    /// Writes all ratings to CSV. Throws std::runtime_error if the file cannot be written.
    void saveCsv(const std::string& path) const;

    /// Returns a short label indicating whether to buy again or avoid.
    static std::string badge(int score);

private:
    std::map<std::pair<int, std::string>, ItemRating> ratings_;
};

#endif
