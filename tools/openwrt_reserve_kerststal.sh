#!/bin/sh
# Run on the OpenWrt router of the 192.168.3.x network (gateway 192.168.3.254), as root:  sh openwrt_reserve_kerststal.sh
# 1. Static DHCP lease: the kerststal ESP32 (MAC below) always gets IP below, hostname "kerststal".
# 2. Permanent ARP entry for that IP/MAC, also after a reboot, so the router never drops the ESP
#    from its neighbour table (that made the stal unreachable now and then).
# Safe to run more than once. The ESP32 always uses its factory MAC, so the MAC itself never changes.
set -e

MAC="d4:e9:f4:ed:9b:04"
IP="192.168.3.24"
NAME="kerststal"
DEV="br-lan" # LAN bridge; check with: ip -4 addr | grep 192.168.3

# --- 1. static DHCP lease -------------------------------------------------------------------
# remove an older entry for this MAC or name, then add a fresh one
for sec in $(uci -X -q show dhcp | grep -iF ".mac='$MAC'" | cut -d. -f2); do uci -q delete "dhcp.$sec" || true; done
for sec in $(uci -X -q show dhcp | grep -F ".name='$NAME'" | cut -d. -f2); do uci -q delete "dhcp.$sec" || true; done
sec=$(uci add dhcp host)
uci set "dhcp.$sec.name=$NAME"
uci set "dhcp.$sec.mac=$MAC"
uci set "dhcp.$sec.ip=$IP"
uci set "dhcp.$sec.leasetime=infinite"
uci set "dhcp.$sec.dns=1"
uci commit dhcp

# drop a running lease for this MAC so the new address is handed out right away
if [ -f /tmp/dhcp.leases ]; then
    grep -viF "$MAC" /tmp/dhcp.leases > /tmp/dhcp.leases.new || true
    mv /tmp/dhcp.leases.new /tmp/dhcp.leases
fi
/etc/init.d/dnsmasq restart

# --- 2. permanent ARP (neighbour) entry -------------------------------------------------------
ip neigh replace "$IP" lladdr "$MAC" dev "$DEV" nud permanent

# keep it after a reboot: add to /etc/rc.local (before its "exit 0"), once
LINE="ip neigh replace $IP lladdr $MAC dev $DEV nud permanent # kerststal"
if ! grep -q "# kerststal" /etc/rc.local 2>/dev/null; then
    if grep -q '^exit 0' /etc/rc.local 2>/dev/null; then
        sed -i "/^exit 0/i $LINE" /etc/rc.local
    else
        echo "$LINE" >> /etc/rc.local
    fi
fi

echo "Done: $MAC -> $IP ($NAME), permanent ARP on $DEV."
echo "Restart the ESP (power or reset button) so it asks for its address again."
ip neigh show "$IP"
