#ifndef FOODPANDA_ORDER_RECEIPTEXPORT_H
#define FOODPANDA_ORDER_RECEIPTEXPORT_H

#include "Menu/Language.h"
#include "Panel/Menu/MenuList.h"

#include <string>

/// Writes a receipt as a UTF-8 text file under @p outputDir and returns the saved path.
/// @p timestamp is when the order was placed. Labels come from @p labelsPath in
/// @p language, or are English when the file or the language is missing.
/// Throws std::runtime_error if the file cannot be written.
std::string exportReceiptToFile(const Receipt& receipt,
                                const std::string& timestamp,
                                Language language,
                                const std::string& outputDir,
                                const std::string& labelsPath = "data/receipt_labels.csv");

#endif
