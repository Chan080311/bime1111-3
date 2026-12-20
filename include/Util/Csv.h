/**
 * @file Csv.h
 * @brief Helpers for the CSV data files (menus, orders, drafts and reports).
 */
#ifndef FOODPANDA_UTIL_CSV_H
#define FOODPANDA_UTIL_CSV_H

#include <string>
#include <string_view>
#include <vector>

namespace csv {

/**
 * @brief Splits one CSV line into fields.
 *
 * A field in double quotes may contain commas, and "" inside it stands for one
 * quote: `A1,"Rice, large","Say ""hi"""` gives `A1`, `Rice, large`, `Say "hi"`.
 * A trailing '\r' is removed first.
 * @throws std::runtime_error if a quoted field is not closed.
 */
std::vector<std::string> splitLine(const std::string& line);

/**
 * @brief Escapes one CSV field, quoting it when it contains ',', '"', '\n', or '\r'.
 */
std::string escapeField(std::string_view field);

/**
 * @brief Formats a vector of fields as a single RFC 4180 CSV line (without trailing newline).
 */
std::string joinLine(const std::vector<std::string>& fields);

/**
 * @brief Parses a whole field as an int; std::stoi must use every character.
 * @throws std::runtime_error naming @p fieldName if the field is not a whole integer.
 */
int parseInt(const std::string& field, const std::string& fieldName);

}  // namespace csv

#endif
