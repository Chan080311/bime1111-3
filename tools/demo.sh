#!/usr/bin/env bash
# Drives the real ./main live, typing the demo commands with a typing effect.
#
#   bash tools/demo.sh              press Space or Enter for the next command
#   bash tools/demo.sh --auto       go on by itself after the seconds listed below
#   bash tools/demo.sh --speed 0.1  seconds per character (default 0.06)
#
# Keys at a stop: Space/Enter = go on, m = type one line yourself, q = quit,
# p = pause (--auto only; any key resumes). After the last command the keyboard
# is yours until you type q.
#
# It runs in a temporary copy of data/, so it always starts from the shipped
# data and never touches data/runtime/.

export LC_ALL=C.UTF-8   # so the Chinese notes are handled by character, not byte

# "SECONDS|command|note", in order. For each step the command and its note are
# typed, stay for $hold seconds to be read, then the note is deleted and the
# command is entered. SECONDS is how long to stay on the result before the next
# command is typed; 0 means nothing to explain, so go straight on in both modes.
# No command is just Enter. opening is the stay on the first screen.
hold=2
opening=2
steps=(
    # 1. Come in: restaurant list, languages
    "2|lang en|切換成英文菜單"
    # 2. Read the menu: stock left, offline QR menu
    "6|107|進入商店頁"
    "15|qr|手機掃描看菜單"
    "0||回到菜單"
    "0|lang zh|切換回中文"
    "0|b|回到餐廳列表"
    # 3. Decide: the wheel, a meal for two
    "2|spin|打開轉盤"
    "2|budget 100|設定預算，含外送費"
    "4|start|開始轉"
    "0|b|離開轉盤"
    "0|107|進入商店頁"
    "7|combo 300 for 2|兩人 300 元推薦套餐"
    # 4. Order: cart, set meal, reset, favorites, reorder
    "5|S1x2 #less rice|點兩份套餐，備註少飯"
    "2|reset cart|清空購物車"
    "0|b|回到餐廳列表"
    "4|fav|查看常點餐點"
    "2|1|直接點第一名"
    "5|again|再點一次上次的訂單"
    "2|S1x2|再加兩份套餐"
    # 5. Check out: coupon, rose, split
    "5|coupon FREESHIP|使用免運優惠券"
    "3|pay|結帳"
    "2|y|加購玫瑰"
    "5|split 3|三個人分帳"
    # 6. Receipt: number and wait, savings, blind box, export
    "8|save|匯出收據"
    # 7. Afterwards: ratings, history, spending, draft cart (q restarts the kiosk)
    "2|rate|替餐點評分"
    "2|2 #too salty|給兩分，備註太鹹"
    "0|b|結束評分"
    "3|history|查看訂單歷史"
    "5|grand total|查看花費統計"
    "0|b|回到訂單歷史"
    "0|b|回到餐廳列表"
    "0|107|進入商店頁"
    "5|A1|再點踩雷的餐點"
    "2|q|還沒結帳就離開"
    "4|resume|恢復購物車草稿"
    "0|reset cart|清空購物車"
    "0|b|回到餐廳列表"
    # 8. The store: restock, price, sales and peak hours
    "0|admin|進入店家後台"
    "0|1234|輸入店家密碼"
    "2|open 107|選擇要管理的店"
    "2|restock A3 10|替賣完的餐點補貨"
    "2|price A1 40|修改價格"
    "0|lock|離開後台"
    "8|stats|銷售排行與尖峰時段"
)

speed=0.06
auto=
usage() { echo "Usage: bash tools/demo.sh [--auto] [--speed SECONDS]" >&2; exit 2; }
while [ $# -gt 0 ]; do
    case $1 in
        --auto) auto=1 ;;
        --speed)
            [[ ${2-} =~ ^[0-9]+(\.[0-9]+)?$ ]] || usage
            speed=$2
            shift ;;
        *) usage ;;
    esac
    shift
done

[ -t 0 ] && [ -t 1 ] || { echo "demo: run this in a terminal" >&2; exit 1; }
cd "$(dirname "$0")/.." || exit 1
program=$PWD/main
[ "$OS" = "Windows_NT" ] && program=$PWD/main.exe
if command -v make >/dev/null; then
    make -s main || exit 1
elif [ ! -x "$program" ] || [ -n "$(find include lib tools/cli -type f -newer "$program")" ]; then
    echo "Building..."
    find lib/Core -name '*.cpp' -exec g++ -std=c++17 -O2 -Iinclude -Ilib/Core \
        -o "$program" tools/cli/main.cpp {} + || exit 1
fi

size=$(stty size)
if [ "${size% *}" -lt 52 ] || [ "${size#* }" -lt 96 ]; then
    echo "This terminal is ${size#* } columns x ${size% *} rows; the QR page needs 96 x 52."
    read -rp "Resize it, then press Enter to start. "
fi

work=$(mktemp -d) || exit 1
saved_tty=$(stty -g)
cleanup() {
    stty "$saved_tty"
    rm -rf "$work"
}
trap cleanup EXIT
trap 'exit 130' INT TERM
trap '' PIPE   # the kiosk may already have quit when we write to it
mkdir "$work/data"
for entry in data/*; do
    [ "$entry" = data/runtime ] || cp -R "$entry" "$work/data/"
done

# The kiosk draws straight to this terminal and reads its commands from fd 3.
start_kiosk() {
    exec 3> >(cd "$work" && exec "$program" "$@")
    kiosk=$!
    sleep 0.5
}

finish() {
    exec 3>&-
    wait "$kiosk"
    exit
}

# Sends one line and waits for the redraw (the wheel spins for about 3 seconds).
send() {
    printf '%s\n' "$1" >&3 2>/dev/null || finish
    if [ "$1" = start ]; then sleep 3.6; else sleep 0.3; fi
    kill -0 "$kiosk" 2>/dev/null || finish
}

type_out() {
    local i
    for ((i = 0; i < ${#1}; ++i)); do
        printf '%s' "${1:i:1}"
        sleep "$speed"
    done
}

# Points from the note back to the command. ASCII, because terminals disagree on
# how wide a Unicode arrow is, and erase must know.
arrow="  <-- "

# Types a command, then the arrow and its note in yellow.
type_step() {
    type_out "$1"
    printf '\033[33m%s' "$arrow"
    type_out "$2"
    printf '\033[0m'
}

# Deletes $1 from the end of the line. A Chinese character is two columns wide.
erase() {
    local i
    for ((i = ${#1} - 1; i >= 0; --i)); do
        if [[ ${1:i:1} = [[:ascii:]] ]]; then
            printf '\b \b'
        else
            printf '\b\b  \b\b'
        fi
        sleep 0.015
    done
}

# Deletes the note and enters the command that is left.
enter() {
    erase "$arrow$1"
    sleep 0.3
    printf '\n'
}

# Lets the presenter type a line, with normal echo and line editing.
manual() {
    local line
    stty "$saved_tty"
    IFS= read -r line || finish
    stty -echo
    send "$line"
}

# Keys pressed while the screen was busy must not trigger the next command.
drain() {
    local key
    while IFS= read -rsn1 -t 0.01 key; do :; done
}

# Quits the kiosk and opens it again, to show that the unfinished cart was saved.
restart() {
    printf 'q\n' >&3
    exec 3>&-
    wait "$kiosk"
    printf '\n$ '
    type_step "./main" "重新打開程式"
    sleep "$hold"
    enter "重新打開程式"
    start_kiosk
}

# Stays on the result: for a key, or for $1 seconds with --auto.
stop() {
    local key
    if [ "$1" = 0 ]; then sleep 0.5; return; fi
    while true; do
        drain
        key=
        if [ -n "$auto" ]; then
            IFS= read -rsn1 -t "$1" key
            [[ $key = [pP] ]] && { IFS= read -rsn1 key || finish; key=; }
        else
            IFS= read -rsn1 key || finish
        fi
        case $key in
            q|Q) finish ;;
            m|M) manual ;;
            ''|' ') return ;;
        esac
    done
}

stty -echo
start_kiosk --demo-data
seconds=$opening
for step in "${steps[@]}"; do
    IFS='|' read -r next command note <<< "$step"
    stop "$seconds"
    type_step "$command" "$note"
    sleep "$hold"
    enter "$note"
    if [ "$command" = q ]; then restart; else send "$command"; fi
    seconds=$next
done

drain
while true; do manual; done
