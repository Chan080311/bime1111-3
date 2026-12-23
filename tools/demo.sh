#!/usr/bin/env bash
# Drives the real ./main live, typing the demo commands with a typing effect.
#
#   bash tools/demo.sh              press Space or Enter to enter each typed command
#   bash tools/demo.sh --auto       enter them by itself after the seconds listed below
#   bash tools/demo.sh --speed 0.1  seconds per character (default 0.06)
#
# Keys at a stop: Space/Enter = go on, m = type one line yourself, q = quit,
# p = pause (--auto only; any key resumes). After the last command the keyboard
# is yours until you type q.
#
# It runs in a temporary copy of data/, so it always starts from the shipped
# data and never touches data/runtime/.

export LC_ALL=C.UTF-8   # so the Chinese notes are handled by character, not byte

# "SECONDS|command|note", in order. Each command is typed first, then its note;
# both wait at the prompt while you talk, then the note is deleted and the command
# is entered. SECONDS is how long the command's result stays on screen, with the
# next command and note typed below it: at least 2, and 0 means nothing to explain
# (2 seconds in both modes, no key needed). No command is just Enter. opening is
# the same for the first screen.
opening=2
steps=(
    # 1. Come in: restaurant list, languages
    "3|lang en|切換成英文菜單"
    # 2. Read the menu: stock left, offline QR menu
    "9|107|進入商店頁"
    "15|qr|手機掃描看菜單"
    "0||回到菜單"
    "0|lang zh|切換回中文"
    "0|b|回到餐廳列表"
    # 3. Decide: the wheel, a meal for two
    "3|spin|打開轉盤"
    "3|budget 100|設定預算，含外送費"
    "8|start|開始轉"
    "0|b|離開轉盤"
    "0|107|進入商店頁"
    "10|combo 300 for 2|兩人 300 元推薦套餐"
    # 4. Order: cart, set meal, reset, favorites, reorder
    "8|S1x2 #less rice|點兩份套餐，備註少飯"
    "3|reset cart|清空購物車"
    "0|b|回到餐廳列表"
    "6|fav|查看常點餐點"
    "4|1|直接點第一名"
    "7|again|再點一次上次的訂單"
    "4|S1x2|再加兩份套餐"
    # 5. Check out: coupon, rose, split
    "7|coupon FREESHIP|使用免運優惠券"
    "5|pay|結帳"
    "3|y|加購玫瑰"
    "8|split 3|三個人分帳"
    # 6. Receipt: number and wait, savings, blind box, export
    "14|save|匯出收據"
    # 7. Afterwards: ratings, history, spending, draft cart (q restarts the kiosk)
    "2|rate|替餐點評分"
    "4|2 #too salty|給兩分，備註太鹹"
    "0|b|結束評分"
    "5|history|查看訂單歷史"
    "8|grand total|查看花費統計"
    "0|b|回到訂單歷史"
    "0|b|回到餐廳列表"
    "0|107|進入商店頁"
    "7|A1|再點踩雷的餐點"
    "2|q|還沒結帳就離開"
    "6|resume|恢復購物車草稿"
    "0|reset cart|清空購物車"
    "0|b|回到餐廳列表"
    # 8. The store: restock, price, sales and peak hours
    "0|admin|進入店家後台"
    "0|1234|輸入店家密碼"
    "4|open 107|選擇要管理的店"
    "4|restock A3 10|替賣完的餐點補貨"
    "4|price A1 40|修改價格"
    "0|lock|離開後台"
    "12|stats|銷售排行與尖峰時段"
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
    sleep 2
    enter "重新打開程式"
    start_kiosk
}

# Waits with the command $2 and note $3 typed but not entered: for a key, or for $1 seconds
# with --auto.
stop() {
    local key
    if [ "$1" = 0 ]; then sleep 2; return; fi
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
            m|M)   # clear the line, take one from the keyboard, then type it again
                erase "$2$arrow$3"
                manual
                type_step "$2" "$3" ;;
            ''|' ') return ;;
        esac
    done
}

stty -echo
start_kiosk --demo-data
seconds=$opening
for step in "${steps[@]}"; do
    IFS='|' read -r next command note <<< "$step"
    type_step "$command" "$note"
    stop "$seconds" "$command" "$note"
    enter "$note"
    if [ "$command" = q ]; then restart; else send "$command"; fi
    seconds=$next
done

drain
while true; do manual; done
