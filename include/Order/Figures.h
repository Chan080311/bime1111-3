/**
 * @file Figures.h
 * @brief Panda figure blind boxes: every paid order draws one (final project).
 *
 * A series is read from data/figures/series.csv (id,name,rarity,chance,line),
 * where chance is the percent chance of that figure; what is left of 100% is
 * the chance of an empty box. The lines in data/figures/lines.csv (key,text)
 * are said for each situation: miss, new, duplicate, pity and complete.
 *
 * Pity: after kPityAfter draws in a row without a Rare or Secret figure, the
 * next draw is always one of them, picked by their own chances.
 *
 * The random source is injected, so tests can choose every draw.
 */
#ifndef FOODPANDA_ORDER_FIGURES_H
#define FOODPANDA_ORDER_FIGURES_H

#include <functional>
#include <map>
#include <string>
#include <vector>

enum class Rarity { Common, Rare, Secret };

/// @return "Common", "Rare" or "Secret".
std::string rarityName(Rarity rarity);

/// @brief One figure of the series.
struct Figure {
    std::string id;    ///< Short ASCII key, like rider.
    std::string name;  ///< Shown to the customer.
    Rarity rarity = Rarity::Common;
    int chance = 0;    ///< Percent chance of drawing it, 1..100.
    std::string line;  ///< What the figure says when it is drawn.
};

/// @brief The figures and the situation lines.
struct FigureSeries {
    std::vector<Figure> figures;
    std::map<std::string, std::string> lines;  ///< By key: miss, new, duplicate, pity, complete.

    /// @return The percent chance of an empty box.
    int missChance() const;
    /// @return The line for @p key, or "" if there is none.
    std::string line(const std::string& key) const;
};

/// Draws in a row without a Rare or Secret figure before the next one is sure.
constexpr int kPityAfter = 10;

/**
 * @brief Reads a series; a missing @p seriesPath gives an empty series.
 * @throws std::runtime_error if a line is invalid or the chances add up to over
 *         100; the message names the file and the line number.
 */
FigureSeries loadFigureSeries(const std::string& seriesPath, const std::string& linesPath);

/// @brief What one draw gave.
struct FigureDraw {
    const Figure* figure = nullptr;  ///< nullptr for an empty box.
    bool isNew = false;              ///< First time this figure was drawn.
    bool pity = false;               ///< The pity rule picked a Rare or Secret.
    bool completed = false;          ///< This draw completed the series.
    std::string message;             ///< The lines to show, joined.
};

/**
 * @brief The customer's collection and the blind-box machine.
 */
class FigureCollection {
public:
    /// Gives a whole number from 0 to bound - 1, evenly.
    using Random = std::function<int(int bound)>;

    FigureCollection() = default;
    /// Uses @p random for draws; without one, a seeded std::mt19937.
    explicit FigureCollection(FigureSeries series, Random random = nullptr);

    /// @return true if there is a series to draw from.
    bool active() const { return !series_.figures.empty(); }
    const FigureSeries& series() const { return series_; }

    /// @brief Opens one blind box. An inactive collection gives an empty draw.
    FigureDraw draw();

    /// @return How many of figure @p id the customer has.
    int count(const std::string& id) const;
    /// @return How many different figures the customer has.
    int owned() const;
    /// @return Draws left until a Rare or Secret is sure, 1..kPityAfter.
    int drawsUntilPity() const { return kPityAfter + 1 - sinceRare_; }

    /// @brief Reads counts saved by save(); a missing file changes nothing.
    void load(const std::string& path);
    /// @brief Writes the counts and the pity counter to @p path, making its folder if needed.
    void save(const std::string& path) const;

private:
    FigureSeries series_;
    Random random_;
    std::map<std::string, int> counts_;
    int sinceRare_ = 0;  ///< Draws in a row without a Rare or Secret.
};

#endif
