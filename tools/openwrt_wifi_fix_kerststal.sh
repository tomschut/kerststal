#!/bin/sh
# Paste into the OpenWrt router (ssh root@192.168.3.254). Shows how the router sees the kerststal
# ESP32, then makes the kerststal WiFi friendlier to ESP32s:
#   - no kick on missed ACKs (disassoc_low_ack=0)
#   - 1 h inactivity allowed (max_inactivity=3600)
#   - PMF optional instead of required (only if it was required)
#   - 802.11r off for this SSID
# Backup of the old config: /etc/config/wireless.bak-kerststal (restore: cp it back, wifi reload)

MAC="d4:e9:f4:ed:9b:04"
SSID="iphigeneia_ExtraWiFi2G"

echo "=== Interface with SSID $SSID"
SEC=$(uci show wireless | grep "\.ssid='$SSID'" | head -n1 | cut -d. -f2)
if [ -z "$SEC" ]; then echo "SSID not found, stopping"; uci show wireless | grep ssid; exit 1; fi
echo "section: $SEC"
uci show wireless."$SEC"
RADIO=$(uci -q get wireless."$SEC".device)
echo "--- radio $RADIO"
uci show wireless."$RADIO" | grep -e channel -e htmode -e band -e hwmode -e country

echo
echo "=== Station info for $MAC"
for dev in $(iw dev | awk '/Interface/ {print $2}'); do
    iw dev "$dev" station get "$MAC" 2>/dev/null | sed "s/^/[$dev] /" \
        | grep -e Station -e signal -e "tx failed" -e "tx retries" -e "inactive time" -e "connected time"
done

echo
echo "=== Last log lines about the ESP / hostapd"
logread | grep -i -e "$MAC" -e "hostapd.*$SSID" | tail -n 40

echo
echo "=== Applying fixes to $SEC"
cp /etc/config/wireless /etc/config/wireless.bak-kerststal
uci set wireless."$SEC".disassoc_low_ack='0'
uci set wireless."$SEC".max_inactivity='3600'
[ "$(uci -q get wireless."$SEC".ieee80211w)" = "2" ] && uci set wireless."$SEC".ieee80211w='1' && echo "PMF: required -> optional"
uci -q get wireless."$SEC".ieee80211r >/dev/null && uci set wireless."$SEC".ieee80211r='0' && echo "802.11r: off"
uci commit wireless
wifi reload
echo "Done. New settings:"
uci show wireless."$SEC" | grep -e disassoc -e inactivity -e ieee80211w -e ieee80211r -e encryption

echo
echo "To watch the next drop live:  logread -f | grep -i -e $MAC -e hostapd"
