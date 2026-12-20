#include "Qr/MenuQrText.h"

std::string menuQrText(const std::string& restaurantName, const Menu& menu) {
    std::string text = restaurantName + '\n';
    for (const std::string& category : menu.categories()) {
        text += category.empty() ? "Menu" : category;
        text += '\n';
        for (const MenuItem& item : menu.items()) {
            if (item.category != category) continue;
            text += item.code + ' ' + item.name + " $" + std::to_string(item.price);
            if (item.soldOut || item.stock == 0) text += " (sold out)";
            text += '\n';
        }
    }
    text += "Order at the kiosk: type codes like A1x2 B1";
    return text;
}
