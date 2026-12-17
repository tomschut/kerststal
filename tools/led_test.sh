#!/usr/bin/env bash
# LED test over the web API: colours on all LEDs, then one LED at a time with its number.
# Usage: tools/led_test.sh [FROM] [TO] [STEP_SECONDS]
#   FROM..TO  LED range to walk (default 0..40: with only the snowman connected it starts at 0)
#   STEP      seconds per LED in the walk (default 0.6)
# Set STAL=http://<ip> to use another address. Ctrl-C stops and turns everything off.
set -u
STAL=${STAL:-http://192.168.3.24}
FROM=${1:-0}
TO=${2:-40}
STEP=${3:-0.6}
BR=80 # brightness 0..255

post() { curl -s -m 5 -X POST "$STAL$1" -o /dev/null -w "%{http_code}"; }
set_leds() { # from to r g b
    [ "$(post "/test/leds/set?from=$1&to=$2&r=$3&g=$4&b=$5&br=$BR")" = 200 ] || echo "  (no answer from the stal)"
}
finish() {
    post "/test/leds/off" >/dev/null
    post "/test/mode?on=0" >/dev/null
    echo
    echo "Off, test mode off."
    exit 0
}
trap finish INT TERM

echo "Stal: $STAL, LEDs $FROM..$TO"
[ "$(post "/test/mode?on=1")" = 200 ] || { echo "Stal does not answer at $STAL"; exit 1; }

echo "1. Colours on all of $FROM..$TO, 2 s each"
for c in "red 255 0 0" "green 0 255 0" "blue 0 0 255" "white 255 255 255"; do
    set -- $c
    echo "   $1"
    set_leds "$FROM" "$TO" "$2" "$3" "$4"
    sleep 2
done

echo "2. One LED at a time ($STEP s each): note the number when a LED you care about lights up"
for ((i = FROM; i <= TO; i++)); do
    printf "\r   LED %-4d" "$i"
    set_leds "$i" "$i" 255 255 255
    sleep "$STEP"
done
echo

finish
