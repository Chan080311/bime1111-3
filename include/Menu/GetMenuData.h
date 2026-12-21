/**
 * @file GetMenuData.h
 * @brief Reads a restaurant's menu from data/menus/<id>.csv, or its saved copy, and saves menus.
 *
 * File format (UTF-8, first line is a header and is skipped):
 * @verbatim
   code,category,name,price,soldOut,tags
   A1,Rice,Braised pork rice,35,no,
   A2,Rice,Chicken leg rice,95,no,hot
   B2,Soup,Miso soup,25,yes,veg;light
   @endverbatim
 * soldOut is yes/no (or true/false, 1/0). tags are separated by ';'.
 * Optional seventh field stock stores remaining portions. Legacy rows default to 100 (0 if sold out).
 */
#ifndef FOODPANDA_MENU_GETMENUDATA_H
#define FOODPANDA_MENU_GETMENUDATA_H

#include "Menu/Menu.h"

#include <string>

/// @return The menu file of restaurant @p restaurantId inside @p directory.
std::string menuPathFor(int restaurantId, const std::string& directory = "data/menus");

/**
 * @brief Reads the menu file at @p path.
 * @throws std::runtime_error if the file cannot be opened or a line is invalid;
 *         the message names the file and the line number.
 */
Menu getMenuData(const std::string& path);

/**
 * @brief Like getMenuData(), but a missing file gives an empty menu.
 * @throws std::runtime_error if the file exists but is invalid.
 */
Menu getMenuDataOrEmpty(const std::string& path);

/**
 * @brief Reads the saved copy of a menu, if any, else the shipped menu.
 *
 * The kiosk saves stock changes and admin edits under @p savedDirectory, so
 * the shipped menus in @p directory stay as they are in git.
 * @return An empty menu if neither file exists.
 * @throws std::runtime_error if the file it reads is invalid.
 */
Menu getLatestMenuData(int restaurantId, const std::string& savedDirectory,
                       const std::string& directory = "data/menus");

/**
 * @brief Atomically writes @p menu to @p path in the standard menu CSV format.
 * @throws std::runtime_error if the file cannot be written.
 */
void saveMenuData(const std::string& path, const Menu& menu);

#endif
