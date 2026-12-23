#include "Order/Figures.h"
#include "Util/Csv.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <random>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace {

Rarity parseRarity(const std::string& field) {
    if (field == "common") return Rarity::Common;
    if (field == "rare") return Rarity::Rare;
    if (field == "secret") return Rarity::Secret;
    throw std::runtime_error("rarity must be common, rare or secret: '" + field + "'");
}

bool rareOrBetter(const Figure& figure) { return figure.rarity != Rarity::Common; }

/// Calls @p handle(fields, lineNumber) for each data line of a CSV file.
template <typename Handle>
bool readCsv(const std::string& path, Handle handle) {
    std::ifstream file(path);
    if (!file) return false;
    std::string line;
    std::getline(file, line);  // header
    int lineNumber = 1;
    while (std::getline(file, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        try {
            handle(csv::splitLine(line));
        } catch (const std::exception& e) {
            throw std::runtime_error(path + ":" + std::to_string(lineNumber) + ": " + e.what());
        }
    }
    return true;
}

}  // namespace

std::string rarityName(Rarity rarity) {
    switch (rarity) {
        case Rarity::Common: return "Common";
        case Rarity::Rare: return "Rare";
        case Rarity::Secret: return "Secret";
    }
    return "Common";
}

int FigureSeries::missChance() const {
    int total = 0;
    for (const auto& figure : figures) total += figure.chance;
    return 100 - total;
}

std::string FigureSeries::line(const std::string& key) const {
    const auto found = lines.find(key);
    return found == lines.end() ? "" : found->second;
}

FigureSeries loadFigureSeries(const std::string& seriesPath, const std::string& linesPath) {
    FigureSeries series;
    int total = 0;
    readCsv(seriesPath, [&](const std::vector<std::string>& fields) {
        if (fields.size() != 5) throw std::runtime_error("expected 5 fields, got " + std::to_string(fields.size()));
        if (fields[0].empty() || fields[1].empty()) throw std::runtime_error("a figure needs an id and a name");
        Figure figure{fields[0], fields[1], parseRarity(fields[2]), csv::parseInt(fields[3], "chance"), fields[4]};
        if (figure.chance < 1 || figure.chance > 100) throw std::runtime_error("chance must be 1 to 100");
        total += figure.chance;
        if (total > 100) throw std::runtime_error("the chances add up to over 100");
        series.figures.push_back(std::move(figure));
    });
    readCsv(linesPath, [&](const std::vector<std::string>& fields) {
        if (fields.size() != 2) throw std::runtime_error("expected 2 fields, got " + std::to_string(fields.size()));
        series.lines[fields[0]] = fields[1];
    });
    return series;
}

FigureCollection::FigureCollection(FigureSeries series, Random random)
    : series_(std::move(series)), random_(std::move(random)) {
    if (!random_) {
        auto engine = std::make_shared<std::mt19937>(std::random_device{}());
        random_ = [engine](int bound) { return std::uniform_int_distribution<int>(0, bound - 1)(*engine); };
    }
}

FigureDraw FigureCollection::draw() {
    FigureDraw result;
    if (!active()) return result;

    // Pick a figure: walk the chances until the roll falls inside one.
    result.pity = sinceRare_ >= kPityAfter;
    int bound = 100;
    if (result.pity) {
        bound = 0;
        for (const auto& figure : series_.figures)
            if (rareOrBetter(figure)) bound += figure.chance;
        if (bound == 0) result.pity = false, bound = 100;  // The series has no Rare figures.
    }
    int roll = random_(bound);
    for (const auto& figure : series_.figures) {
        if (result.pity && !rareOrBetter(figure)) continue;
        if (roll < figure.chance) {
            result.figure = &figure;
            break;
        }
        roll -= figure.chance;
    }

    sinceRare_ = result.figure && rareOrBetter(*result.figure) ? 0 : sinceRare_ + 1;
    if (!result.figure) {
        result.message = series_.line("miss");
        return result;
    }
    int& count = counts_[result.figure->id];
    result.isNew = count == 0;
    ++count;
    result.completed = result.isNew && owned() == static_cast<int>(series_.figures.size());

    // The figure's own line, then what the situation calls for.
    std::vector<std::string> parts;
    if (result.pity) parts.push_back(series_.line("pity"));
    parts.push_back(result.figure->line);
    parts.push_back(series_.line(result.completed ? "complete" : result.isNew ? "new" : "duplicate"));
    for (const auto& part : parts)
        if (!part.empty()) result.message += (result.message.empty() ? "" : " ") + part;
    return result;
}

int FigureCollection::count(const std::string& id) const {
    const auto found = counts_.find(id);
    return found == counts_.end() ? 0 : found->second;
}

int FigureCollection::owned() const {
    int owned = 0;
    for (const auto& figure : series_.figures)
        if (count(figure.id) > 0) ++owned;
    return owned;
}

void FigureCollection::load(const std::string& path) {
    std::map<std::string, int> counts;
    int sinceRare = 0;
    readCsv(path, [&](const std::vector<std::string>& fields) {
        if (fields.size() != 2) throw std::runtime_error("expected 2 fields, got " + std::to_string(fields.size()));
        const int value = csv::parseInt(fields[1], "count");
        if (value < 0) throw std::runtime_error("count must be 0 or more");
        if (fields[0] == "#pity") sinceRare = value;
        else counts[fields[0]] = value;
    });
    counts_ = std::move(counts);
    sinceRare_ = std::min(sinceRare, kPityAfter);
}

void FigureCollection::save(const std::string& path) const {
    const auto folder = std::filesystem::path(path).parent_path();
    std::error_code ignored;  // A folder that cannot be made fails the open below.
    if (!folder.empty()) std::filesystem::create_directories(folder, ignored);
    std::ofstream file(path, std::ios::trunc);
    if (!file) throw std::runtime_error("Cannot write " + path);
    file << "id,count\n";
    for (const auto& [id, count] : counts_) file << id << ',' << count << '\n';
    file << "#pity," << sinceRare_ << '\n';
}
