#!/bin/sh
# mijia360-free services. Usage: start.sh all | video | web | led | ssh | cloud | image | ir | clock | center | allow HOST
# Runs from the card: the camera's own system stays as it is.
XF=$(cd "$(dirname "$0")" && pwd)
CARD=${XF%/*}
RUN=/tmp/xf
mkdir -p $RUN
log() { echo "$(TZ=UTC0 date '+%Y-%m-%d %H:%M:%S') $*" >> $RUN/log; }
stop() { for p in $(pidof "$1"); do kill $p; done; }
CR=$(printf '\r')
get() { # the shell's own read: each sed, tr or head costs about 60 ms on this camera
  [ -f "$XF/config.txt" ] || return 0
  while IFS= read -r l || [ -n "$l" ]; do case $l in "$1="*) l=${l#*=}; printf '%s\n' "${l%"$CR"}"; return ;; esac; done < "$XF/config.txt"
}

# The driver counts the base only from 0 to 31, but the real travel is about 60 steps: the stock boot calibration (right 15,
# left 31, right to ptz-x) only reaches the left end when the head starts near it, so after a reboot the head may face backwards.
# We count the base ourselves and center at every boot. Front is 30 steps from the left end (measured 17/12/2026).
H_CENTER=26; H_TRAVEL=60; V_CENTER=7   # front measured on one camera; the owner's own (CENTER=, Front of the camera on the page) wins
hpos() { cat $RUN/hpos 2>/dev/null || { center >/dev/null; cat $RUN/hpos; }; }   # unknown: find the end first
pan() { # base: $1 steps, never past either end
  p=$(hpos); t=$((p + $1)); [ $t -lt 0 ] && t=0; [ $t -gt $H_TRAVEL ] && t=$H_TRAVEL
  [ $t = $p ] || $XF/bin/motor h $((t - p)) >/dev/null || return 1
  echo $t > $RUN/hpos
}
center() { # base: the whole travel left, in short pushes (a long one makes the motor buzz at the end), then to the front
  i=0; while [ $i -lt $((H_TRAVEL / 6)) ]; do $XF/bin/motor h -6 >/dev/null || return 1; i=$((i + 1)); done
  c=$(get CENTER); case "$c" in ''|*[!0-9]*) c=$H_CENTER ;; esac; [ $c -le $H_TRAVEL ] || c=$H_CENTER
  $XF/bin/motor h $c >/dev/null || return 1
  echo $c > $RUN/hpos
  set -- $($XF/bin/motor pos | tr '=' ' ')   # "h 30 v 6"; the lens the driver knows
  $XF/bin/motor v $((V_CENTER - $4)) >/dev/null
}


video() { # our RTSP server, port 554, with the page's user and password (Digest): rtsp://<camera>/full
  u=$(get USER); h=$(get HA1)
  [ -n "$u" ] && [ -n "$h" ] || { stop video; log "video off: no password yet"; return; }   # setup on the page starts it
  stop video   # the new copy waits for the old one to let go of the port; again after a password change
  log "video start"
  ( $XF/bin/video -a "$u:$h" </dev/null >>$RUN/log 2>&1 & )
}

web() { # busybox httpd with the page and cgi-bin/api, only on 127.0.0.1:8080; tlsd serves it as HTTPS (443) and, when the owner chose no HTTPS, as it is (80)
  stop httpd; stop tlsd
  log "web start, https"
  httpd -p 127.0.0.1:8080 -h $XF/www -c $XF/httpd.conf
  ( $XF/bin/tlsd /mnt/data/mijia360 mijia360-free 8080 $XF/config.txt </dev/null >>$RUN/log 2>&1 & )
  # no HTTPS after 60 s (key not written, binary missing): the page on plain port 80, so nobody is locked out
  ( sleep 60; grep -q ':01BB 00000000:0000 0A' /proc/net/tcp || { log "no https: page on port 80"; httpd -p 80 -h $XF/www -c $XF/httpd.conf; } ) &
}

ssh() { # dropbear (MIT) on port 22, user root, password set on the page; off by default
  stop dropbearmulti; sleep 1
  [ "$(get SSH)" = 1 ] || { log "ssh off"; return; }
  hash=$(get SSH_HASH); [ -n "$hash" ] || { log "ssh off: no password yet"; return; }
  # root's password lives only in memory: a copy of passwd or shadow mounted over the stock one
  f=passwd; grep -q '^root:x:' /etc/passwd && [ -f /etc/shadow ] && f=shadow
  umount /etc/$f 2>/dev/null
  sed "s|^root:[^:]*:|root:$hash:|" /etc/$f > $RUN/$f && chmod 600 $RUN/$f
  mount --bind $RUN/$f /etc/$f || { log "ssh off: could not set the password"; return; }
  mkdir -p $XF/ssh   # host key kept on the card so the fingerprint survives restarts
  [ -s $XF/ssh/host_ed25519 ] || $XF/bin/dropbearmulti dropbearkey -t ed25519 -f $XF/ssh/host_ed25519 >/dev/null 2>&1
  # Keys in $XF/ssh/authorized_keys also log in. /root is read-only: a small tmpfs over it holds the .ssh folder.
  if [ -s $XF/ssh/authorized_keys ]; then
    grep -q ' /root tmpfs' /proc/mounts || mount -t tmpfs -o size=64k,mode=755 none /root
    mkdir -p /root/.ssh && chmod 700 /root/.ssh && cp $XF/ssh/authorized_keys /root/.ssh/ && chmod 600 /root/.ssh/authorized_keys
  fi
  $XF/bin/dropbearmulti dropbear -r $XF/ssh/host_ed25519 -p 22 -j -k </dev/null >>$RUN/log 2>&1
  # with SSH up, the hack's passwordless root telnet goes away (it comes back only while SSH is off)
  if pidof dropbearmulti >/dev/null; then log "ssh on port 22"; stop telnetd; else log "ssh did not start"; fi
}

killcmd() { for p in $(ps | grep "$1" | grep -v grep | sed 's/^ *\([0-9]*\).*/\1/'); do kill $p 2>/dev/null; done; }

# If the stock video app dies, starting it again leaves our video with no frames (the encoder is set up only once per
# boot). So restartd restarts the whole camera instead: video, motor and IR are back in about a minute.
watchconf() { echo 'miio_avstreamer "/mnt/data/miio_av/miio_avstreamer" "/sbin/reboot" "/bin/echo running"' > $RUN/restartd.conf; }

# With the cloud off the stock video app still calls the remote access servers (TUTK) about once a second and pings
# www.baidu.com. There is no firewall in this kernel, so every public address gets an "unreachable" route: it beats the
# default route and survives DHCP renewals. The private ranges stay out of the list, so the house network, a VPN or
# another VLAN keep working.
PUBLIC="0.0.0.0/5 8.0.0.0/7 11.0.0.0/8 12.0.0.0/6 16.0.0.0/4 32.0.0.0/3 64.0.0.0/3 96.0.0.0/6 100.0.0.0/10 100.128.0.0/9
101.0.0.0/8 102.0.0.0/7 104.0.0.0/5 112.0.0.0/5 120.0.0.0/6 124.0.0.0/7 126.0.0.0/8 128.0.0.0/3 160.0.0.0/5 168.0.0.0/8
169.0.0.0/9 169.128.0.0/10 169.192.0.0/11 169.224.0.0/12 169.240.0.0/13 169.248.0.0/14 169.252.0.0/15 169.255.0.0/16
170.0.0.0/7 172.0.0.0/12 172.32.0.0/11 172.64.0.0/10 172.128.0.0/9 173.0.0.0/8 174.0.0.0/7 176.0.0.0/4 192.0.0.0/9
192.128.0.0/11 192.160.0.0/13 192.169.0.0/16 192.170.0.0/15 192.172.0.0/14 192.176.0.0/12 192.192.0.0/10 193.0.0.0/8
194.0.0.0/7 196.0.0.0/6 200.0.0.0/5 208.0.0.0/4"
internet() { for n in $PUBLIC; do ip route "$1" unreachable $n 2>/dev/null; done; }   # add = blocked, del = open

allow() { # opens the way to one host we really use (clock, notices) and to the DNS servers; prints the host's addresses
  gw=$(ip route | sed -n 's/^default via \([0-9.]*\).*/\1/p' | head -n 1)
  way() { ip route get "$1" >/dev/null 2>&1 || { [ -n "$gw" ] && ip route add "$1" via "$gw" 2>/dev/null; }; }
  for d in $(sed -n 's/^nameserver \([0-9.]*\).*/\1/p' /etc/resolv.conf); do way $d; done
  case "$1" in
    *[!0-9.]*) a=$(nslookup "$1" 2>/dev/null | sed -n '/^Name:/,$s/^Address [0-9]*: \([0-9.]*\).*/\1/p') ;;
    *) a=$1 ;;
  esac
  for i in $a; do way $i; echo $i; done
}

# The stock app records motion to MIJIA_RECORD_VIDEO on the card, and its setting has no "never" (motion_record=off records
# all the time). So we flip its own motion switch, the one it uses to sleep, in its memory: 0 off, 1 on. Lost at each boot.
# The address belongs to one build only (3.3.6_2018120515, the one in our image); with any other the app is left alone.
stock_motion() {
  a=$(pidof miio_avstreamer); case $(md5sum /mnt/data/miio_av/miio_avstreamer) in 47a0edea6024f90242c07259801e4a7a*) ;; *) a= ;; esac
  [ -n "$a" ] && printf "\\$1\\0\\0\\0" | dd of=/proc/$a/mem bs=4 seek=77183 count=1 conv=notrunc 2>/dev/null
  # read back: this busybox dd ends with an error even when it wrote
  [ -n "$a" ] && [ "$(dd if=/proc/$a/mem bs=4 skip=77183 count=1 2>/dev/null | hexdump -e '1/4 "%d"')" = "$1" ] || log "stock recording not changed"
}

# In low light the stock app drops the sensor to 5 fps, and in between it switches 5/15 every few seconds: the video stutters.
# Its order comes from libispctrl.so ("echo w sen_fps 5 > /proc/isp328/command"): a # in place of the 5 makes it a
# command the driver ignores, so the sensor stays at 15. Same rules as above: one build only, checked first, lost at each boot.
stock_fps() {
  a=$(pidof miio_avstreamer); l=/mnt/data/imi/lib/libispctrl.so
  case $(md5sum $l 2>/dev/null) in bd282479543d16fb2a21efa1906869fc*) ;; *) return 0 ;; esac
  b=$(grep -m 1 "r-xp.*libispctrl" /proc/$a/maps 2>/dev/null | cut -d- -f1); [ -n "$b" ] || return 0
  o=$((0x$b + 4124))
  [ "$(dd if=/proc/$a/mem bs=1 skip=$o count=15 2>/dev/null)" = "echo w sen_fps " ] || { log "stock fps not changed"; return 0; }
  printf '#' | dd of=/proc/$a/mem bs=1 seek=$((o + 15)) count=1 conv=notrunc 2>/dev/null
  [ "$(dd if=/proc/$a/mem bs=1 skip=$((o + 15)) count=1 2>/dev/null)" = "#" ] && isp sen_fps 15 || log "stock fps not changed"
}

cloud() { # the stock Xiaomi cloud stays blocked for good: no logs sent, no way out to the internet
  internet add; stock_motion 0; stock_fps
  stop restartd
  # restartd brings back whatever dies: ours watches only the video app (video, motor and IR depend on it)
  watchconf
  /mnt/data/restartd/restartd -i 30 -c $RUN/restartd.conf
  for c in miio_client_helper miio_client miio_recv_line miot_devicekit miio_ota miio_smb crond 'curl -k'; do killcmd "$c"; done
  # the stock app reboots the camera when it has no TUTK server and this says cloud_connected
  nvram set network_status=device_init >/dev/null
  pidof sink >/dev/null || ( $XF/bin/sink </dev/null >/dev/null 2>&1 & )
  rm -f /tmp/imilog.tar.gz /mnt/data/imi/imi_log/*.tar.gz
  log "cloud blocked"
}

isp() { echo "w $1 $2" > /proc/isp328/command; }
image() { # /proc/isp328: 0-255 with 128 the stock middle; mirror and flip 0/1
  for k in BRIGHTNESS:brightness CONTRAST:contrast SATURATION:saturation SHARPNESS:sharpness MIRROR:mirror FLIP:flip; do
    v=$(get ${k%%:*}); [ -n "$v" ] && isp ${k#*:} "$v"
  done
}

ir() { # auto: the stock app follows the light sensor. on/off: fixed night or day picture
  case $(get IR_MODE) in
    on) isp daynight 1 ;;
    off) isp daynight 0 ;;
  esac
}

clock() { # with the cloud off nobody sets the clock: NTP every 6 hours. The zone goes to /etc/TZ (link to the flash)
  [ -f $RUN/clock.pid ] && kill $(cat $RUN/clock.pid) 2>/dev/null
  tz=$(get TZ); [ -n "$tz" ] && [ "$(cat /etc/TZ 2>/dev/null)" != "$tz" ] && echo "$tz" > /etc/TZ
  # every minute until the first answer (at boot the Wi-Fi is not up yet), then every 6 hours
  ( while :; do a=$(allow "$(get NTP | grep . || echo pool.ntp.org)" | head -n 1); if [ -n "$a" ] && ntpd -q -n -p "$a" >/dev/null 2>&1; then log "clock synced"; sleep 21600; else sleep 60; fi; done ) </dev/null >/dev/null 2>&1 &
  echo $! > $RUN/clock.pid
}

wifi_card() { # wifi.txt in the root of the card (first install and rescue) goes to the nvram, is deleted and the camera restarts
  f=$CARD/wifi.txt; [ -f "$f" ] || return 0
  wf() { sed -n "s/^[^A-Z]*$1=//p" "$f" | tr -d '\r' | head -n 1; }   # [^A-Z]*: Notepad may put a mark before the first line
  s=$(wf SSID); p=$(wf PASSWORD); ip=$(wf IP | tr -d ' ')
  [ -n "$s$p$ip" ] || return 0   # still blank, as it comes in the zip
  o='(25[0-5]|2[0-4][0-9]|1[0-9][0-9]|[1-9]?[0-9])'
  printf '%s' "$s" | grep -Eq '^[^"\\]{1,32}$' || { wifi_bad 'SSID needs 1 to 32 characters, without " or \'; return 0; }
  [ -z "$p" ] || printf '%s' "$p" | grep -Eq '^[^"\\]{8,63}$' || { wifi_bad 'PASSWORD needs 8 to 63 characters, without " or \ (empty for an open network)'; return 0; }
  [ -z "$ip" ] || printf '%s' "$ip" | grep -Eq "^$o\.$o\.$o\.$o$" || { wifi_bad 'IP is not an address (leave it empty if in doubt)'; return 0; }
  k=WPA; [ -n "$p" ] || k=NONE
  nvram set "miio_ssid=$s" set "miio_passwd=$p" set miio_key_mgmt=$k >/dev/null && nvram commit >/dev/null || { wifi_bad 'could not save it in the camera'; return 0; }
  # the old fixed address belongs to the old network: IP= empty goes back to the router's address
  { grep -v '^NET_' $XF/config.txt 2>/dev/null
    [ -z "$ip" ] || printf 'NET_MODE=manual\nNET_IP=%s\nNET_MASK=255.255.255.0\nNET_GW=%s.1\nNET_DNS=%s.1\n' "$ip" "${ip%.*}" "${ip%.*}"
  } > $XF/config.new && mv $XF/config.new $XF/config.txt
  rm -f "$f"; sync
  [ ! -f "$f" ] || { log "wifi.txt applied, but the card is read-only: no restart"; return 0; }   # or it would restart forever
  log "wifi.txt applied"; reboot
}
card_note() { [ "$(tr -d '\r' < $CARD/address.txt 2>/dev/null)" = "$1" ] || { printf '%s\r\n' "$1" > $CARD/address.txt; sync; }; }
wifi_bad() { log "wifi.txt not used: $1"; echo "wifi.txt not used: $1" > $RUN/wifi_bad; card_note "wifi.txt not used: $1"; }

open_wifi() { # the stock script writes key_mgmt=open, which wpa_supplicant refuses: an open network never connected
  [ "$(nvram get miio_key_mgmt)" = NONE ] || return 0
  ( c=/tmp/wpa_supplicant.conf; n=0
    until grep -q 'key_mgmt=open' $c 2>/dev/null; do n=$((n + 1)); [ $n -lt 60 ] || exit; sleep 1; done
    sleep 3; sed -i 's/key_mgmt=open/key_mgmt=NONE/' $c
    wpa_supplicant -Dwext -iwlan0 -c$c -B; log "open Wi-Fi" ) </dev/null >/dev/null 2>&1 &
}

address() { # address.txt in the root of the card: where the page is, or why there is no page
  ( n=0; while :; do
      a=$(ifconfig wlan0 2>/dev/null | sed -n 's/.*inet addr:\([0-9.]*\).*/\1/p')
      case "$a" in
        ''|192.168.14.1) n=$((n + 1))   # 192.168.14.1: the stock app's own network, when there is no Wi-Fi set
          [ $n = 24 ] && [ ! -f $RUN/wifi_bad ] && card_note "Not connected to the Wi-Fi. Fill in wifi.txt again (2.4 GHz network only)."
          sleep 5 ;;
        *) card_note "http://$a$([ ! -f $RUN/wifi_bad ] || { printf ' - '; cat $RUN/wifi_bad; })"; sleep 60 ;;
      esac
    done ) </dev/null >/dev/null 2>&1 &
}

net() { # fixed address: after the stock DHCP got the Wi-Fi up, ours replaces it
  [ "$(get NET_MODE)" = manual ] || return 0
  ip=$(get NET_IP); mask=$(get NET_MASK); gw=$(get NET_GW); dns=$(get NET_DNS)
  [ -n "$ip" ] && [ -n "$mask" ] || { log "fixed address: IP or mask missing, DHCP kept"; return 0; }
  ( n=0; until ifconfig wlan0 2>/dev/null | grep -q 'inet addr' || [ $n -ge 120 ]; do n=$((n + 1)); sleep 1; done
    killcmd udhcpc
    ifconfig wlan0 "$ip" netmask "$mask" up
    [ -n "$gw" ] && { route del default 2>/dev/null; route add default gw "$gw"; }
    [ -n "$dns" ] && echo "nameserver $dns" > /tmp/resolv.conf
    log "fixed address $ip" ) </dev/null >/dev/null 2>&1 &
}

motion() { # camwatch reads the video when motion or recording is on; md.sh sends the notices; rec.sh says when to record
  killcmd md.sh; killcmd rec.sh; stop camwatch; rm -f $RUN/rec
  md=$(get MD); r=$(get REC)
  [ "$md" = 1 ] || { [ -n "$r" ] && [ "$r" != off ]; } || { log "motion and recording off"; return 0; }
  ( $XF/bin/camwatch </dev/null >/dev/null 2>&1 & )
  ( CONF=$XF/config.txt sh $XF/md.sh </dev/null >/dev/null 2>&1 & )
  case $r in always|schedule|motion) ( CONF=$XF/config.txt sh $XF/rec.sh </dev/null >/dev/null 2>&1 & ) ;; esac
}

led() { # applies LED_MODE to the two status LEDs (/sys/class/leds/BLUE and RED)
  m=$(get LED_MODE); [ -n "$m" ] || m=auto
  case "$m" in
    off)    b=0; r=0 ;;
    blue)   b=1; r=0 ;;
    orange) b=0; r=1 ;;   # this model's warm LED is RED; closest to the stock orange
    *)      b=1; r=0 ;;   # auto: steady blue while running (event logic comes later)
  esac
  echo $b > /sys/class/leds/BLUE/brightness 2>/dev/null
  echo $r > /sys/class/leds/RED/brightness 2>/dev/null
  echo "$m" > $RUN/led
}

case "$1" in
  all) # the date on the video lives in the nvram (stock app): the page shows what the camera really does
    [ -n "$(get OSD)" ] || echo "OSD=$( [ "$(nvram get watermark)" = off ] && echo 0 || echo 1)" >> $XF/config.txt
    wifi_card; open_wifi; net; cloud; video; web; address; led; ssh; clock; motion; ( sleep 30; cloud; led; image; ir; sleep 30; center; log "centered at boot: $($XF/bin/motor pos)"; sleep 20; log "20 s later: $($XF/bin/motor pos)" ) & ;;   # center after the stock calibration is over   # cloud, led, image and ir again (the stock restartd starts after us) after the stock app sets them during boot
  center) center ;;
  pan) pan "$2" ;;
  motion|rec) motion ;;
  video) video ;;
  web) web ;;
  led) led ;;
  ssh) ssh ;;
  cloud) cloud ;;
  image) image ;;
  ir) ir ;;
  clock) clock ;;
  allow) allow "$2" ;;
  *) echo "usage: $0 all|video|web|led|ssh|cloud|image|ir|clock|motion|center"; exit 1 ;;
esac
