#!/bin/bash
# What start.sh does with the card: wifi.txt, address.txt, open Wi-Fi and no video before a password.
# Run in Linux with busybox: bash tests/test-card.sh. The camera's own commands are fakes that only write down the call.
D=$(cd "$(dirname "$0")/.." && pwd); T=$(mktemp -d); trap 'pkill -f "$T" 2>/dev/null; rm -rf "$T"' EXIT
bad=0; ok() { if [ "$1" = "$2" ]; then echo "ok   $3"; else echo "FAIL $3: got [$1], wanted [$2]"; bad=1; fi; }
mkdir -p $T/b $T/card/mijia360/bin $T/run
for a in sed grep tr head cat date sleep mkdir mv rm printf kill; do ln -s "$(command -v busybox)" $T/b/$a; done
fake() { printf '#!/bin/sh\n%s\n' "$2" > $T/b/$1; chmod +x $T/b/$1; }
# like the real one (run under qemu on 17/12/2026): each pair needs its own "set"; anything else is an error
fake nvram 'case $1 in set) while [ $# -gt 0 ]; do [ "$1" = set ] || exit 1; echo "$2" >> '$T'/nvram; shift 2; done ;; get) sed -n "s/^$2=//p" '$T'/nvram | tail -n 1 ;; esac'
fake reboot "echo x >> $T/reboot"; fake sync :; fake pidof 'exit 1'; fake tail 'exec busybox tail "$@"'
fake ifconfig "cat $T/ip 2>/dev/null"; fake wpa_supplicant "echo x > $T/wpa"
printf '#!/bin/sh\necho "$@" > %s/video\n' $T > $T/card/mijia360/bin/video; chmod +x $T/card/mijia360/bin/video
# the functions only, without the last part that runs them; /tmp goes to the scratch folder
sed -e '/^case "\$1" in/,$d' -e "s#^RUN=.*#RUN=$T/run#" -e "s#/tmp/wpa_supplicant#$T/wpa_supplicant#" -e "s#^XF=.*#XF=$T/card/mijia360#" $D/src/start.sh > $T/f.sh
run() { timeout ${W:-5} env PATH="$T/b:/usr/sbin:/usr/bin:/sbin:/bin" busybox sh -c ". $T/f.sh; $1" </dev/null >/dev/null 2>&1; }
C=$T/card; nv() { grep "^$1=" $T/nvram | tail -n 1 | cut -d= -f2-; }
new() { rm -f $T/nvram $T/reboot $C/address.txt $T/run/wifi_bad; printf 'USER=a\nNET_MODE=manual\nNET_IP=10.0.0.9\n' > $C/mijia360/config.txt; printf "$1" > $C/wifi.txt; run wifi_card; }
note() { tr -d '\r\n' < $C/address.txt; }

new 'SSID=Minha Rede\r\nPASSWORD=senha & 1234$x\r\nIP=\r\n'
ok "$(nv miio_ssid)|$(nv miio_passwd)|$(nv miio_key_mgmt)" 'Minha Rede|senha & 1234$x|WPA' "name with space, password with symbols"
ok "$(ls $C/wifi.txt 2>/dev/null)|$(cat $T/reboot)" "|x" "file deleted, one restart"
ok "$(cat $C/mijia360/config.txt)" "USER=a" "old fixed address dropped, the rest of the settings kept"
new '\357\273\277SSID=Aberta\r\nPASSWORD=\r\nIP= 192.168.7.50\r\n'
ok "$(nv miio_ssid)|$(nv miio_passwd)|$(nv miio_key_mgmt)" "Aberta||NONE" "open network, file with the Notepad mark"
ok "$(grep -c . $C/mijia360/config.txt)|$(sed -n 's/^NET_GW=//p' $C/mijia360/config.txt)" "6|192.168.7.1" "fixed address from IP="
new 'SSID=\r\nPASSWORD=\r\nIP=\r\n'
ok "$(ls $C)|$(ls $T/nvram $T/reboot 2>/dev/null)" "$(printf 'mijia360\nwifi.txt')|" "blank file from the zip left alone"
for f in 'SSID=a"b\nPASSWORD=12345678\n' 'SSID=Casa\nPASSWORD=1234567\n' 'SSID=Casa\nPASSWORD=12345678\nIP=192.168.1.300\n' 'SSID=\nPASSWORD=12345678\n' 'SSID=123456789012345678901234567890123\n'; do
  new "$f"; ok "$(ls $T/nvram $T/reboot 2>/dev/null)|$(note | cut -c1-18)" "|wifi.txt not used:" "refused with the reason: $(printf "$f" | head -n 3 | tr '\n' ' ')"
  note | grep -q 12345678 && ok leak none "password in address.txt"
done
new 'SSID=Casa\nPASSWORD=12345678\n'; rm $T/reboot; printf 'SSID=Casa\nPASSWORD=12345678\n' > $C/wifi.txt; rm $T/b/rm; fake rm :; run wifi_card
ok "$(ls $T/reboot 2>/dev/null)" "" "card that cannot delete the file does not restart forever"
rm -f $T/b/rm; ln -s "$(command -v busybox)" $T/b/rm; rm -f $C/wifi.txt

new ''; echo '  inet addr:192.168.1.77  Bcast:192.168.1.255' > $T/ip; W=2 run 'address; sleep 2'
ok "$(note)" "http://192.168.1.77" "address on the card"
touch -d 2001-01-01 $C/address.txt; W=2 run 'address; sleep 2'
ok "$(date -r $C/address.txt +%Y)" 2001 "same address: the card is not written again"
new 'SSID=Casa\nPASSWORD=1\n'; W=2 run 'address; sleep 2'; ok "$(note | cut -c1-40)" "http://192.168.1.77 - wifi.txt not used:" "connected by the old Wi-Fi: address and the reason"
echo '  inet addr:192.168.14.1 ' > $T/ip; new ''; sed -i 's/sleep 5 ;;/sleep 0.02 ;;/' $T/f.sh; W=3 run 'address; sleep 3'
ok "$(note | cut -c1-26)" "Not connected to the Wi-Fi" "camera's own network does not count as connected"

printf 'network={\n        key_mgmt=open\n}\n' > $T/wpa_supplicant.conf; echo miio_key_mgmt=WPA > $T/nvram; run 'open_wifi; sleep 1'
ok "$(grep -c open $T/wpa_supplicant.conf)|$(ls $T/wpa 2>/dev/null)" "1|" "network with password: nothing changed"
echo miio_key_mgmt=NONE > $T/nvram; run 'open_wifi; sleep 4'
ok "$(grep -c 'key_mgmt=NONE' $T/wpa_supplicant.conf)|$(cat $T/wpa)" "1|x" "open network: configuration fixed and started"

H=0123456789abcdef0123456789abcdef
echo REC=off > $C/mijia360/config.txt; run 'video; sleep 1'; ok "$(ls $T/video 2>/dev/null)" "" "no password: no video"
printf 'USER=eu\n' > $C/mijia360/config.txt; run 'video; sleep 1'; ok "$(ls $T/video 2>/dev/null)" "" "half a password: no video"
printf "USER=eu\nHA1=$H\n" > $C/mijia360/config.txt; run 'video; sleep 1'; ok "$(cat $T/video)" "-a eu:$H" "with password: video on, always with it"
[ $bad = 0 ] && echo "ALL OK"; exit $bad
