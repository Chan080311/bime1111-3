#ifndef FOODPANDA_RECEIPT_EXPORT_H
#define FOODPANDA_RECEIPT_EXPORT_H

#include "Menu/Language.h"
#include "Panel/Menu/MenuPanel.h"

#include <string>

/// Exports a receipt as a UTF-8 text file under outputDir and returns the saved path.
/// Throws std::runtime_error if the directory or file cannot be written.
std::string exportReceiptToFile(const Receipt& receipt,
                                Language language,
                                const std::string& outputDir = "receipts",
                                const std::string& labelsPath = "data/receipt_labels.csv");

#endif