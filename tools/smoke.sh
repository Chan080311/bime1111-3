#!/bin/sh
# Builds and drives the kiosk with color, then checks the plain CLI flag.
cd "$(dirname "$0")/.." || exit 1
make -s main || exit 1
program=./main
[ "$OS" = "Windows_NT" ] && program=./main.exe

raw=$(printf '%s\n' "open 107" "qr" "" "a1x2 B1 #no cilantro, extra soup A9" "A3" "C2*100" "u" "pay" "n" "" \
    "sort rating" "open 999" "help" "b" "q" | "$program" --no-clear --reset) || exit 1
plain=$(printf '%s\n' "107" "qr" "b" "q" | "$program" --no-color --no-clear) || exit 1
# The session above drew a blind box; --reset must clear that collection too.
reset=$(printf '%s\n' "figures" "b" "q" | "$program" --no-color --no-clear --reset) || exit 1
esc=$(printf '\033')
out=$(printf '%s\n' "$raw" | sed "s/$esc\\[[0-?]*[ -/]*[@-~]//g" | tr -d '\r')

status=0
expect() {
    if ! printf '%s\n' "$out" | grep -qF -- "$1"; then
        echo "smoke: missing: $1"
        status=1
    fi
}
expect "FoodPanda  /  Restaurants"
expect "FoodPanda  /  Phone menu"
expect "Scan with your phone camera to read the menu."
expect "Press Enter or type b to go back to the menu."
expect "Your cart"
expect "Braised pork rice, 1"
expect "Note: no cilantro, extra"
expect "No item A9."
expect "is sold out"
expect "Quantity must be a number 1-99: 'C2*100'"
expect "Undid the last add."
expect "Order #001"
expect 'Total paid'
expect '$70'
expect "Ready for a new order."
expect "Sorted by rating"
expect "Restaurant 999 was not found."
expect "update ID FEE RATING"
expect "Bye!"

if ! printf '%s\n' "$raw" | grep -qF "${esc}[30;107m"; then
    echo "smoke: missing QR colors with --no-clear"
    status=1
fi
if printf '%s\n' "$raw" | grep -qF "${esc}[2J"; then
    echo "smoke: unexpected screen clear with --no-clear"
    status=1
fi
if printf '%s\n' "$plain" | grep -qF "$esc"; then
    echo "smoke: unexpected ESC with --no-color --no-clear"
    status=1
fi

if ! printf '%s\n' "$reset" | grep -qF "Collected 0 / 6"; then
    echo "smoke: --reset kept the figure collection"
    status=1
fi

# GNU wc -L measures display columns under a UTF-8 locale.
width=$(printf '%s\n' "$out" | LC_ALL=C.UTF-8 wc -L)
if [ "$width" -gt 96 ]; then
    echo "smoke: a line exceeds 96 columns ($width)"
    status=1
fi
frame_start=$(printf '\342\224')
wrong=$(printf '%s\n' "$out" | LC_ALL=C grep "^$frame_start" | while IFS= read -r row; do
    width=$(printf '%s' "$row" | LC_ALL=C.UTF-8 wc -L)
    [ "$width" -eq 96 ] || echo "$width columns: $row"
done)
if [ -n "$wrong" ]; then
    echo "smoke: uneven frame rows"
    echo "$wrong"
    status=1
fi

[ "$status" -eq 0 ] && echo "smoke: OK"
exit "$status"
