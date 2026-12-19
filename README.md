# FoodPanda Kiosk（期末專題）

延續作業的 FoodPanda 訂餐軟體。HW5 只能「瀏覽餐廳」，期末加上「選完餐廳之後」：看菜單、用點餐碼點餐、購物車、結帳和手機 QR 菜單。

課程限制：只能用 C++ 標準函式庫（gtest 只能在測試裡用），不能呼叫作業系統 API、不能執行外部程式、不能連網。違反就是零分，所以每次交件前都要跑 `make check`。

## 建置與執行

在專案資料夾執行（程式會讀 `data/restaurants.csv` 和 `data/menus/`）：

```sh
make            # 用 g++ 建置，產生 ./main
./main          # 開始；--no-clear 不清除畫面（方便用管線餵指令）
make check      # 檢查有沒有違反課程規範
make test       # 建置並執行 gtest 單元測試（需要先安裝 gtest）
make CXX=clang++ BUILD=build-clang   # 換 clang++ 建置
```

也可以用 CMake（3.16 以上）：

```sh
cmake -S . -B build
cmake --build build
./build/main
```

WSL Ubuntu 要安裝 CMake 和 gtest：`sudo apt install cmake libgtest-dev`。

Windows 使用者請先在 PowerShell 或 cmd 執行 `chcp 65001`，再執行 `./main.exe`，讓中文與框線以 UTF-8 正確顯示。`--no-color` 關閉 ANSI 色彩，`--no-clear` 關閉清畫面。若用管線擷取純文字輸出，請同時使用這兩個選項。建議終端機寬度至少 80 欄；手機菜單的 QR 碼頁面最高約 45 行，請把視窗拉到至少 45 行高，否則 QR 碼上半部會被捲走而無法掃描。指令不分大小寫（例如 `QR`、`PAY`），只有 `#` 後面的備註會保留原本的大小寫。

## 操作方式

所有輸入都是「打一行字再按 Enter」，因為不能用作業系統 API 讀取單一按鍵。

餐廳頁：
- 輸入餐廳編號（例如 `107` 或 `open 107`）開啟菜單。用 `n` 和 `p` 翻頁。
- `fee 30` 設定最高外送費，`rating 4.5` 設定最低星等，`clear` 清除篩選條件。
- 星等可輸入 0 至 5，四捨五入至小數點後一位。原本大於 5 的整數寫法仍可用，例如 `rating 45` 等於 4.5 顆星。
- 用 `sort id`、`sort fee` 或 `sort rating` 排序。
- `show 8` 將每頁顯示數量設為 8（可設 1 至 8），餐廳、菜單和訂單歷史頁都會套用此設定。
- `history` 開啟訂單歷史；輸入 `n` / `p` 翻頁、輸入訂單編號（例如 `101A01`）查看明細，再輸入 `b` 返回先前頁面。

菜單頁：
- 若這次使用期間曾在該餐廳結帳，進入菜單時會自動提醒上次的訂單編號與購買內容（含數量、品項、備註及是否加購玫瑰花），例如 `Last order (101A01): 2 × 蛋餅, 1 × 紅茶 (#no ice), Rose add-on. Type again to reorder.`。
- 輸入 `again` 可將上次在該餐廳結帳的所有餐點與備註原封不動加入購物車（若品項已售完或下架會略過並提示）；若沒有歷史訂單則顯示提示訊息。
- 點餐碼：`A1x2 B1 #no cilantro, extra soup C2*3`
  - 代碼是字母加數字，大小寫都可以；`x` 或 `*` 後面接數量 1–99；
  - `#` 後面是前一道菜的備註，一直到下一個代碼為止。
- `u` 復原上一筆，`n` 和 `p` 翻菜單頁，`b` 回餐廳列表。
- `reset cart` 一次清空整個購物車，留在原頁，可以重新點餐。菜單頁和轉盤頁都能使用，清空前的品項無法用 `u` 恢復。
- `qr` 顯示手機菜單的 QR 碼，掃描後可離線閱讀菜單。按 Enter 或輸入 `b` 回菜單，購物車會保留。使用 `--no-color` 時請在深色背景上顯示 QR 碼。
- `combo 150` 依預算推薦一套餐點（套餐推薦）：每個分類最多選一道、不選售完的，優先湊齊最多分類，再盡量用滿預算。可加 `veg`（只要素食）或 `mild`（不要辣），例如 `combo 150 veg mild`。推薦後照顯示的代碼輸入即可加入購物車。（轉盤頁的 `budget 100` 是單品價格上限，兩者不同。）
- `lang en` 切換菜單語言（zh、en、ja、ko、de、es、th、vi、id），購物車會保留；也可以用 `./main --lang en` 啟動。翻譯在 `data/menus_i18n/`，沒有翻譯的菜維持原名。
- `pay` 會進入外送結帳確認頁，選擇是否加購玫瑰花（`+$50`）：輸入 `y`（或 `yes`）加購並結帳、輸入 `n`（或 `no`）直接結帳，或輸入 `b` 返回先前的頁面（購物車會保留）。結帳後會顯示商品明細、外送費、玫瑰花加購費（若有）、總付款金額與收據備註（加購玫瑰花會顯示「讓花代替我陪在你旁邊」，未加購會顯示「一個人也要好好生活」）。按 Enter 回到餐廳列表，即可開始新的訂單。

餐點轉盤：
- 在餐廳頁輸入 `spin` 開啟轉盤。轉盤會從所有餐廳中挑選未售完的餐點；同一餐廳的不同品項仍各自成為選項。
- `budget 100` 只保留價格不超過 100 元的餐點；`veg` 只保留菜單標記 `veg` 的餐點。輸入 `all` 清除預算與素食條件。
- 輸入 `start` 會快速更新 3×3 九宮格的黃色高亮，最後停在抽中的餐點；右側會顯示購物車。輸入代碼與數量（如 `A1x2`）加入抽中店家的購物車，輸入 `pay` 結帳；`b` 回餐廳頁。
- `Selected` 列會以 `Selected: 104 小島咖啡 Island Coffee / 奶油司康 Butter scone  B1 $65` 顯示抽中店家與餐點；在 spin 頁輸入店家 ID（例如 `101`）可開啟該店菜單，輸入 `b` 回 spin 時購物車會保留。
- 轉盤頁面底下會顯示目前條件。若沒有符合條件的餐點，請調整設定後再試。

訂單歷史：
- 菜單頁會照常顯示餐點分類標題。分類資料也會隨訂單保存。
- 在歷史頁輸入 `grand total` 開啟消費統計頁，查看含外送費的消費總額，以及早餐、飲品等分類的花費與佔總消費比例；外送費與玫瑰花加購（若有）也會顯示其金額和比例。
- 按 Enter 或輸入 `b` 回到訂單歷史。

輸入 `help` 或 `?` 可查看完整指令。店主可用 `update 102 25 49` 更新外送費與星等（店主指令的星等用 0 至 50 的整數）。用 `q` 離開。

`data/` 內的每家餐廳都有菜單，例如 `data/menus/107.csv`（中英文）、`108.csv`、`114.csv`。

## 程式結構

```
include/                    lib/Core/
  DeliveryApp.h               DeliveryApp.cpp          App：餐廳、菜單、手機菜單、收據與說明頁
  Kiosk.h                     Kiosk.cpp                指令迴圈（原本在 main.cpp）
  Restaurant/                 Restaurant/              HW4/HW5：篩選、排序、更新
  Panel/                      Panel/                   HW5：Composite 畫面元件
    Component/ Restaurant/      Component/ Restaurant/
    Menu/                       Menu/                  菜單、購物車與收據
  Menu/                       Menu/                    新：菜單資料、讀取 CSV
  Order/                      Order/                   新：購物車、點餐碼解析、點餐狀態
  Qr/                         Qr/                      新：QR 編碼與終端機繪製
  Util/                       Util/                    新：中文字寬、CSV 工具
tools/cli/main.cpp          程式進入點
tools/check_rules.sh        課程規範檢查（make check）
data/                       餐廳和菜單資料
docs/HW5-README.md          HW5 原本的說明（輸出格式規格）
```

## 和 HW5 相比的改動

- 延續 HW5 的 Composite 結構，以 80 欄 Unicode 框線和 ANSI 色彩呈現。畫面用終端機欄寬對齊中英文。
- `RestaurantData` 加了 `findById()`，可由餐廳編號開啟菜單。
- 標頭檔的 `#pragma once` 改成標準的 include guard，避免被當成編譯器擴充功能。

## 還沒做的部分（分給組員）

| 項目 | 位置 | 說明 |
|---|---|---|
| 訂單日誌 | `OrderSession::placeOrder()` | 寫入檔案，當機後能復原；給廚房叫號用 |
| 店家後台 | 新頁面 | PIN、改價格、標售完、翻譯 |
| 多語言 | 新模組 | 菜單翻譯檔，沒翻譯時用預設語言 |
