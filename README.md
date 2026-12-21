# FoodPanda Kiosk（期末專題）

延續作業的 FoodPanda 訂餐軟體。HW5 只能「瀏覽餐廳」，期末加上「選完餐廳之後」：看菜單、用點餐碼點餐、購物車、結帳和手機 QR 菜單。

課程限制：只能用 C++ 標準函式庫（gtest 只能在測試裡用），不能呼叫作業系統 API、不能執行外部程式、不能連網。違反就是零分，所以每次交件前都要跑 `make check`。

## 建置與執行

在專案資料夾執行（程式會讀 `data/restaurants.csv` 和 `data/menus/`，執行時產生的資料寫在 `data/runtime/`）：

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

Windows 使用者請先在 PowerShell 或 cmd 執行 `chcp 65001`，再執行 `./main.exe`，讓中文與框線以 UTF-8 正確顯示。`--no-color` 關閉 ANSI 色彩，`--no-clear` 關閉清畫面。若用管線擷取純文字輸出，請同時使用這兩個選項。建議終端機寬度至少 96 欄；手機菜單的 QR 碼頁面最高約 52 行，請把視窗拉到至少 52 行高，否則 QR 碼上半部會被捲走而無法掃描。指令不分大小寫（例如 `QR`、`PAY`），只有 `#` 後面的備註會保留原本的大小寫。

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
  - 代碼是字母加數字，大小寫都可以；`x` 或 `*` 後面接數量 1–99（分開打的 `A1 x2` 也可以）；
  - `#` 後面是前一道菜的備註，一直到下一個代碼為止。
- 忘了打 `#` 時（例如 `A2 不要蔥`），餐點仍會加入，並提示備註要寫成 `A2 #不要蔥`。
- 右側購物車的「Total + $25 delivery」是含外送費、扣掉折價券後要付的金額（不含玫瑰加購）。
- `u` 復原上一筆，`n` 和 `p` 翻菜單頁，`b` 回餐廳列表；購物車有東西時，第一次 `b` 只會提醒會清空購物車，要再按一次 `b` 才離開。
- `reset cart` 一次清空整個購物車，留在原頁，可以重新點餐。菜單頁和轉盤頁都能使用，清空前的品項無法用 `u` 恢復。
- `qr` 顯示手機菜單的 QR 碼，掃描後可離線閱讀菜單。按 Enter 或輸入 `b` 回菜單，購物車會保留。使用 `--no-color` 時請在深色背景上顯示 QR 碼。
- `combo 300 for 2` 依預算（含這家店的外送費，例如外送 $25 時餐點最多 $275）替一群人各配一份餐（套餐推薦，`for 2` 可省略、最多 6 人）：每人每個分類最多一道、不選售完的，優先讓每個人都湊齊最多分類，再挑「原價總值」最高的組合，最後才比誰比較便宜。餐廳有套餐優惠時（`data/deals/<餐廳編號>.csv`，例如 107 的 `S1` 滷肉飯套餐 = A1+B1+C2 只要 $70，原價 $80），推薦會自動判斷用套餐還是單點比較划算，並顯示省了多少。可加 `veg`（只要素食）或 `mild`（不要辣），例如 `combo 300 for 2 veg mild`。推薦後照顯示的代碼輸入即可加入購物車，套餐也像一般餐點一樣用代碼點（如 `S1x2`）。（轉盤頁的 `budget 100` 是單品價格上限，兩者不同。）
- `lang en` 切換菜單語言（zh、en、ja、ko、de、es、th、vi、id），購物車會保留；也可以用 `./main --lang en` 啟動。翻譯在 `data/menus_i18n/`，沒有翻譯的菜維持原名。
- `pay` 會進入外送結帳確認頁，選擇是否加購玫瑰花（`+$50`）：輸入 `y`（或 `yes`）加購並結帳、輸入 `n`（或 `no`，或直接按 Enter）不加購直接結帳，或輸入 `b` 返回先前的頁面（購物車會保留）。結帳後會顯示商品明細、外送費、玫瑰花加購費（若有）、總付款金額與收據備註（加購玫瑰花會顯示「讓花代替我陪在你旁邊」，未加購會顯示「一個人也要好好生活」）。收據上也會顯示取餐號碼（就是訂單編號）、前面還有幾單，以及預估等待時間：廚房一次做一單、先到先做，每單基本 5 分鐘、每份餐點再加 2 分鐘，所以要等前面的單做完才輪到你。按 Enter 回到餐廳列表，即可開始新的訂單。

餐點轉盤：
- 在餐廳頁輸入 `spin` 開啟轉盤。轉盤會從所有餐廳中挑選未售完的餐點；同一餐廳的不同品項仍各自成為選項。
- `budget 100` 只保留「餐點價格加該店外送費」不超過 100 元的餐點，抽中時也會顯示外送費；`veg` 只保留菜單標記 `veg` 的餐點。輸入 `all` 清除預算與素食條件。
- 輸入 `start` 會快速更新 3×3 九宮格的黃色高亮，最後停在抽中的餐點；右側會顯示購物車。輸入代碼與數量（如 `A1x2`）加入抽中店家的購物車，輸入 `pay` 結帳；`b` 回餐廳頁。
- `Selected` 列會以 `Selected: 104 小島咖啡 Island Coffee / 奶油司康 Butter scone  B1 $65` 顯示抽中店家與餐點；在 spin 頁輸入店家 ID（例如 `101`）可開啟該店菜單，輸入 `b` 回 spin 時購物車會保留。
- 轉盤頁面底下會顯示目前條件。若沒有符合條件的餐點，請調整設定後再試。

庫存與商家管理：
- 菜單價格右側的 Remaining 為尚可加入購物車的份數；加入購物車會預留數量，`u` 或 `reset cart` 會釋放，成功 `pay` 才會正式扣除並儲存至 `data/runtime/menus/<ID>.csv` 的 stock 欄（`data/menus/` 的原始菜單不會被改動）。
- 所有現有餐點初始為 30 份，原本已售完的餐點為 0 份。讀取舊版六欄 CSV 時，未停售餐點預設 100 份。
- 套餐庫存由各組成餐點的庫存決定，單點和套餐共同使用同一庫存。
- 從餐廳頁輸入 `admin`、PIN（原專案預設 `1234`）、`open 101` 選擇店家。
- `restock A1 10` 增加 A1 十份並恢復販售；`setstock A1 20` 將庫存設為 20，設為 0 則停止販售。
- `additem A9 50 20 "Breakfast" "New sandwich"` 新增商品，依序為代碼、價格、庫存、分類、名稱；含空格的分類和名稱須用雙引號。代碼不得與既有菜或套餐重複。
- `soldout A1` 暫停 / 恢復販售（庫存為零時須先補貨）；`lock` 或在店家列表輸入 `b` 都會上鎖並離開商家管理，下次進入要重新輸入 PIN。畫面上不會顯示 PIN。
- `--no-persist` 模式下庫存和管理員變更只保留於本次執行，不會修改 CSV。此專案為單機操作，不支援多程序同時扣庫存。

訂單歷史：
- 菜單頁會照常顯示餐點分類標題。分類資料也會隨訂單保存。
- 在歷史頁輸入 `grand total` 開啟消費統計頁，查看含外送費的消費總額，以及早餐、飲品等分類的花費與佔總消費比例；外送費與玫瑰花加購（若有）也會顯示其金額和比例。
- 按 Enter 或輸入 `b` 回到訂單歷史。

輸入 `help` 或 `?` 可查看完整指令。店主進入 `admin` 並輸入 PIN 後，可用 `update 102 25 49` 更新外送費與星等（星等用 0 至 50 的整數）；在餐廳頁直接輸入 `update` 只會提示要先進後台。用 `q` 離開。

優惠券、續單與統計：
- `coupons` 列出可用的優惠碼（在 `data/coupons.csv`），`coupon PANDA50` 套用、`coupon clear` 取消；折扣會顯示在收據上並存進訂單紀錄。
- 用 `q` 離開時購物車會自動存檔；下次在餐廳頁輸入 `resume` 可接著點（已售完的品項會略過）。`last` 重點上一筆訂單，`fav` 顯示最常點的餐點。
- `stats` 或 `stats 107` 顯示銷售排行與尖峰時段圖，`export` 匯出 `data/runtime/sales_report.csv`。

`data/` 內的每家餐廳都有菜單，例如 `data/menus/107.csv`（中英文）、`108.csv`、`114.csv`。

## 資料檔與重設

- `data/` 底下進版控的檔案（餐廳、菜單、翻譯、套餐、優惠券）是出貨資料，程式執行時**不會改動**它們。
- 執行時產生的東西都寫在 `data/runtime/`（不進版控）：訂單紀錄 `orders.csv`、未結帳的購物車 `draft_cart.csv`、銷售報表 `sales_report.csv`，以及扣過庫存或被店家後台改過的菜單 `menus/<ID>.csv`。某家店在這裡有菜單時，就會優先讀這份。
- `./main --reset` 會先刪掉 `data/runtime/`，回到出貨時的狀態。Demo 前建議用它開始。
- `./main --demo-data` 會把 `data/runtime/orders.csv` 換成一組示範訂單，方便展示歷史與統計頁。
- `./main --no-persist` 不讀寫訂單、購物車和菜單，所有變更只保留在這次執行；只有手動輸入 `export` 時仍會寫出 `data/runtime/sales_report.csv`。

## 程式結構

```
include/                    lib/Core/
  DeliveryApp.h               DeliveryApp.cpp          App：餐廳、菜單、手機菜單、收據與說明頁
  Kiosk.h                     Kiosk.cpp                指令迴圈（原本在 main.cpp）
  Restaurant/                 Restaurant/              HW4/HW5：篩選、排序、更新
  Panel/                      Panel/                   HW5：Composite 畫面元件
    Component/ Restaurant/      Component/ Restaurant/
    Menu/                       Menu/                  菜單、購物車與收據
    History/ Stats/             History/ Stats/        訂單歷史、消費統計、銷售與尖峰圖
    Admin/ Favorites/           Admin/ Favorites/      店家後台、常點餐點
  Menu/                       Menu/                    新：菜單資料、CSV、多語言、套餐優惠
  Order/                      Order/                   新：購物車、點餐碼、優惠券、套餐推薦、
                                                       廚房叫號、訂單存檔與銷售分析
  Qr/                         Qr/                      新：QR 編碼與終端機繪製
  Util/                       Util/                    新：中文字寬、CSV 工具
tools/cli/main.cpp          程式進入點
tools/check_rules.sh        課程規範檢查（make check）
data/                       餐廳、菜單、翻譯、套餐與優惠券（出貨資料，不會被改動）
data/runtime/               執行時產生的訂單、購物車、報表與庫存（不進版控）
docs/HW5-README.md          HW5 原本的說明（輸出格式規格）
```

## 和 HW5 相比的改動

- 延續 HW5 的 Composite 結構，以 96 欄 Unicode 框線和 ANSI 色彩呈現。畫面用終端機欄寬對齊中英文。
- `RestaurantData` 加了 `findById()`，可由餐廳編號開啟菜單。
- 標頭檔的 `#pragma once` 改成標準的 include guard，避免被當成編譯器擴充功能。
