#include "Menu/GetMenuData.h"
#include "Util/Csv.h"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <unordered_set>

namespace {

bool parseSoldOut(const std::string& field) {
    if (field.empty() || field == "no" || field == "false" || field == "0") return false;
    if (field == "yes" || field == "true" || field == "1") return true;
    throw std::runtime_error("soldOut must be yes or no: '" + field + "'");
}

std::vector<std::string> parseTags(const std::string& field) {
    std::vector<std::string> tags;
    std::string tag;
    for (char c : field + ";") {
        if (c != ';') {
            tag += c;
        } else if (!tag.empty()) {
            tags.push_back(tag);
            tag.clear();
        }
    }
    return tags;
}

std::string joinTags(const std::vector<std::string>& tags) {
    std::string out;
    for (std::size_t i = 0; i < tags.size(); ++i) {
        if (i > 0) out += ';';
        out += tags[i];
    }
    return out;
}

Menu readMenu(std::ifstream& file, const std::string& path) {
    std::vector<MenuItem> items;
    std::unordered_set<std::string> codes;
    std::string line;
    std::getline(file, line);  // header
    int lineNumber = 1;
    while (std::getline(file, line)) {
        ++lineNumber;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        try {
            const auto fields = csv::splitLine(line);
            if (fields.size() != 6 && fields.size() != 7) throw std::runtime_error("expected 6 or 7 fields, got " + std::to_string(fields.size()));
            // Use Menu's validation and code normalization for each row.
            const Menu row({{fields[0], fields[1], fields[2], csv::parseInt(fields[3], "price"),
                             parseSoldOut(fields[4]), parseTags(fields[5]),
                             fields.size() == 7 ? csv::parseInt(fields[6], "stock") :
                                 (parseSoldOut(fields[4]) ? 0 : MenuItem::kDefaultStock)}});
            const auto& item = row.items().front();
            if (!codes.insert(item.code).second) {
                throw std::invalid_argument("Duplicate menu code " + item.code);
            }
            items.push_back(item);
        } catch (const std::exception& e) {
            throw std::runtime_error(path + ":" + std::to_string(lineNumber) + ": " + e.what());
        }
    }
    return Menu(items);
}

}  // namespace

std::string menuPathFor(int restaurantId, const std::string& directory) {
    return directory + "/" + std::to_string(restaurantId) + ".csv";
}

Menu getMenuData(const std::string& path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open " + path);
    return readMenu(file, path);
}

Menu getMenuDataOrEmpty(const std::string& path) {
    std::ifstream file(path);
    if (!file) return Menu{};
    return readMenu(file, path);
}

Menu getLatestMenuData(int restaurantId, const std::string& savedDirectory,
                       const std::string& directory) {
    const std::string savedPath = menuPathFor(restaurantId, savedDirectory);
    std::ifstream saved(savedPath);
    if (saved) return readMenu(saved, savedPath);
    return getMenuDataOrEmpty(menuPathFor(restaurantId, directory));
}

void saveMenuData(const std::string& path, const Menu& menu) {
    if (path.empty()) throw std::runtime_error("Menu path is empty");
    const std::filesystem::path filePath(path);
    const auto parent = filePath.parent_path();
    if (!parent.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(parent, ec);
    }

    const std::filesystem::path tempPath = filePath.string() + ".tmp";
    std::ofstream out(tempPath, std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("Cannot open menu file for writing: " + path);

    out << "code,category,name,price,soldOut,tags,stock\n";
    for (const auto& item : menu.items()) {
        out << csv::joinLine({
            item.code,
            item.category,
            item.name,
            std::to_string(item.price),
            item.soldOut ? "yes" : "no",
            joinTags(item.tags),
            std::to_string(item.stock),
        }) << '\n';
    }
    out.flush();
    out.close();
    if (!out) {
        std::error_code ignored;
        std::filesystem::remove(tempPath, ignored);
        throw std::runtime_error("Failed writing menu file: " + path);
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
            throw std::runtime_error("Cannot replace menu file: " + path);
        }
    }
}
