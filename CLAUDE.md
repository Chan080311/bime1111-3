# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

A terminal FoodPanda ordering kiosk in C++ (course final project, extending HW4/HW5). User-facing docs and the command list are in `README.md` (Traditional Chinese); the original HW5 spec is `docs/HW5-README.md`; the grading rules are `docs/final-project-grading-rules.pdf`.

## Course rules (a violation scores zero for the whole team)

From section 8 of the grading rules. They apply to product code (`include/`, `lib/`, `tools/cli/`):

- C++ standard library only (the project builds as C++17; the rules allow up to C++23). No third-party libraries, header-only ones included. No compiler extensions (`asm`, `#pragma`, `__attribute__`, `__builtin*`).
- gtest is allowed only in `tests/`; the `main` executable must not link it.
- No OS APIs (POSIX, Windows), no running external programs (`std::system`, `popen`, `exec*`).
- No network or external services, local databases included: the program must run fully offline. This is why the phone-menu QR code holds the menu as plain text, not a URL.
- External code snippets must be cited in a comment. Existing files use `Source: the course HW5 skeleton (see docs/HW5-README.md)`.
- UI is text-only in the terminal. ANSI escapes for color, clearing and cursor movement are allowed.

`make check` (`sh tools/check_rules.sh`) greps for the common violations. It also warns about non-ASCII characters in source files, so write UTF-8 text in sources as `\x` escapes, as the existing code and tests do.

## Commands

Run everything from the repository root: the program and some tests read `data/restaurants.csv` and `data/menus/` by relative path.

```sh
make                 # build ./main (objects in build/)
make test            # build and run all gtest tests (needs libgtest-dev)
make check           # course rule check; run before every submission
sh tools/smoke.sh    # build and drive ./main through a scripted session
./build/unit_tests --gtest_filter='QrTest.*'          # one suite
./build/unit_tests --gtest_filter='KioskTest.CommandsIgnoreCaseButNotesKeepIt'  # one test
printf '107\nA1x2\npay\nn\n\nq\n' | ./main --no-clear --no-color --no-persist   # scripted run, plain text, writes nothing
```

CI (`.github/workflows/ci.yml`) runs all of the above on every push and PR: g++ with `-Werror`, clang++, CMake/ctest, `make check` (non-ASCII in sources fails there), and the smoke test.

CMake works too: `cmake -S . -B build && cmake --build build && ctest --test-dir build`. Alternate compiler: `make CXX=clang++ BUILD=build-clang`.

Without `make` or an installed gtest, build directly with g++:

```sh
g++ -std=c++17 -O2 -Wall -Wextra -pedantic-errors -Iinclude -Ilib/Core $(find lib/Core -name '*.cpp') tools/cli/main.cpp -o main
# tests: add -Itests, the googletest include dir, gtest-all.cc and gtest_main.cc, all of tests/*.cpp, and -pthread
```

## Architecture

Three layers, wired together in `tools/cli/main.cpp`:

- **Model:** `Restaurant/` (filtering, sorting and owner updates, from HW4/HW5), `Menu/` (menu items with stock, the CSV reader and writer, `Deal` set meals, and `Language` for translated menus), `Order/` (cart with undo, order-code parser, `OrderSession`, `OrderHistory`, `Coupon`, `Budget` combo suggestions, `Kitchen` pick-up times, `OrderStorage` for the order journal and draft cart, `SalesAnalytics`), and `Qr/` (a self-written QR encoder). None of these know about the screen.
- **View:** `Panel/` is a Composite tree. Everything drawn is a `Renderable` with `render(std::ostream&)`, and a `Panel` holds child renderables. Components keep references to model objects and read live state each time they render; nothing pushes updates to them. A shared `Feedback` (message + style) is shown by every page's `CommandBar`.
- **Controller:** `DeliveryApp` owns the model and one root `Panel` per `DeliveryApp::Page` (Restaurants, Menu, Checkout, Receipt, Help, Qr, History, HistoryDetail, GrandTotal, Spin, Stats, Admin, Favorites, Figures, Rate), and renders whichever page is current. `Kiosk` is the read-a-line, update, re-render loop. `Kiosk::handle` dispatches on the current page *before* generic commands: Receipt, Help, Qr, Spin, GrandTotal, Checkout, HistoryDetail, Stats, Admin, Favorites, Figures and Rate act as modal pages. `pay` opens Checkout (the optional rose add-on): `y`/`n` place the order, `b` goes back; tests that pay must answer it. After them come the global `help`/`history`/`show`, then the per-page handlers.

Menus are loaded through an injected `Kiosk::MenuLoader` and saved through an optional `Kiosk::MenuSaver` (stock after checkout, admin edits); always go through `Kiosk::menuFor(id)`, which applies the current language (the default `zh` returns the loaded menu untouched, so tests' fake menus are not replaced). Tests construct `DeliveryApp` and `Kiosk` with in-memory restaurants and fake menus, then call `kiosk.handle("...")` and inspect `app.page()`, `kiosk.message()` or the rendered string.

## Conventions that span files

- **96 columns:** every rendered line must fit `ui::kWidth` (96, in `Panel/Component/Terminal.h`; it was 80 until the inventory column was added). Measure with `text::displayWidth` (CJK counts as 2), never `size()`. `ScreenTest` enforces this in both color modes.
- **Clearing and color:** with `--no-clear --no-color` the output must contain no ESC bytes at all (tested). Only emit `\x1B[2J\x1B[H` when `clearScreen` is true, and in `Kiosk::animateSpin` too.
- **Case:** command words are lowercased in `Kiosk::handle`. Order lines are passed through raw, because notes after `#` keep their case. Item codes (`a1` → `A1`) and order IDs (`101a01`) are case-insensitive.
- **Order code grammar** (`Order/OrderCode`): `A1x2 B1 #note C2*3` means letter+digits, an optional `x`/`*` quantity of 1–99, and a `#` note that belongs to the previous item. A separate lower-case `x2` or `*2` right after an item sets its quantity (upper-case `X2` stays a code). Words after an item without `#` are reported once, with a hint to add `#`.
- **Budgets include delivery:** `combo` subtracts the restaurant's delivery fee from the budget first, the spinner's `budget` compares price + delivery fee, and the cart shows `Total + $FEE delivery` (after coupons, before the rose).
- **Leaving a menu with a non-empty cart** takes `b` twice in a row (`Kiosk::leaveRequested_`); any other command in between cancels it. On the rose prompt, Enter means no rose.
- **Ratings** are stored as integer tenths (0–50). User input `rating 4.5` becomes 45; the owner command `update ID FEE RATING` takes 0–50 directly.
- **Totals:** checkout totals, receipts and history include the restaurant's delivery fee. Cart lines keep their menu category, which the history page's `grand total` spending summary groups by.
- **Default page size** is 5 (`show 1`–`show 8`), applied to the restaurant, menu and history lists.

## QR phone menu

- `MenuQrText` builds the plain-text payload. `QrCode.cpp` handles byte mode, a UTF-8 ECI header when there are non-ASCII bytes, Reed–Solomon parity and block interleaving. `QrMatrix.cpp` handles module placement, the 8 masks and penalty scoring. `QrRender.cpp` draws two module rows per terminal line with half-block characters.
- The code plus its 4-module quiet zone must fit `ui::kWidth` (96 columns), which caps it at version 17: about 580 bytes at error-correction level Low. A menu that is too large throws `std::length_error`, and the kiosk shows an error and stays on the menu.
- In color mode the QR is black on bright white. With `--no-color` the block glyphs are the *light* modules, so it only scans on a dark terminal background. The QR screen is up to about 52 rows tall.
- `QrTest` checks the encoder against ISO/IEC 18004 tables (capacities, format and version words, reference codewords).

## Data files

- `data/restaurants.csv`: `id,name,deliveryFee,rating`.
- `data/menus/<id>.csv`: `code,category,name,price,soldOut,tags,stock`. `soldOut` is yes/no, tags are separated by `;` (`veg` drives the spinner's vegetarian filter), and an old six-column file gets a default stock.
- `data/menus_i18n/<id>.csv`: `code,cat_zh,name_zh,cat_en,name_en,...` for 9 languages. `LanguageDataTest` checks every file matches its menu and every translated menu fits the screen width.
- `data/deals/<id>.csv` (set meals) and `data/coupons.csv`.
- `data/receipt_labels.csv`: the labels of a saved receipt, one row per menu language.
- A restaurant without a menu file opens with an empty menu (`getMenuDataOrEmpty`).
- All files have a header row and are UTF-8 with mixed Chinese and English names.
- **The shipped files under `data/` are never written at run time.** `tools/cli/main.cpp` sends everything the kiosk writes to `data/runtime/` (git-ignored): `orders.csv`, `draft_cart.csv`, `sales_report.csv`, `collection.csv` (blind-box figures), `item_ratings.csv` (dish ratings), `receipts/` (receipts saved with `save`), and `menus/<id>.csv` with updated stock or admin edits. `getLatestMenuData` reads the saved menu first and falls back to `data/menus/`. `--reset` deletes `data/runtime/`, `--no-persist` keeps orders, the draft cart and menus in memory (only an explicit `export` still writes the report), and `--demo-data` replaces its `orders.csv` with sample orders. Tests use temporary folders, never `data/runtime/`.
