#!/bin/sh
# Motion notice. camwatch compares each H.264 frame with the running average and writes the uptime to /tmp/xf/md_seen
# on motion; this turns MD_LEVEL into its threshold (/tmp/xf/md_ratio) and, on a new detection, sends one notice
# to MD_URL (ntfy) and/or MD_HA (Home Assistant), then 60 s quiet. The camera has no HTTPS: plain HTTP only.
# Usage: md.sh (watch, started by start.sh) | md.sh test (one notice now)
CONF=${CONF:-$(cd "$(dirname "$0")" && pwd)/config.txt}
RUN=/tmp/xf
get() { sed -n "s/^$1=//p" "$CONF" 2>/dev/null | tr -d '\r' | head -n 1; }
log() { echo "$(TZ=UTC0 date '+%Y-%m-%d %H:%M:%S') $*" >> $RUN/log; }
up() { cut -d. -f1 /proc/uptime; }

px=$(get PROXY); [ -n "$px" ] && export http_proxy="http://${px#http://}"   # busybox wget reads it

get_url() { # get_url URL: busybox wget has no timeout option, so it is stopped after 10 s
  h=${px:-$1}; h=${h#http://}; h=${h%%/*}   # start.sh blocks the internet while the Xiaomi cloud is off
  sh "$(dirname "$0")/start.sh" allow "${h%%:*}" >/dev/null 2>&1
  wget -q -O /dev/null "$1" 2>/dev/null & p=$!
  n=0; while kill -0 $p 2>/dev/null && [ $n -lt 10 ]; do sleep 1; n=$((n + 1)); done
  kill $p 2>/dev/null && { log "motion: notice timed out (${1%%\?*})"; return 1; }
  wait $p
}

notify() { # ntfy and/or a Home Assistant webhook (HA accepts GET once the webhook trigger allows it); ok if one went out
  r=1; ha=$(get MD_HA)
  [ -n "$ha" ] && get_url "$ha" && r=0
  url=$(get MD_URL); [ -n "$url" ] || return $r
  name=$(get HOSTNAME); name=${name:-mijia360}
  case $(get MD_LANG) in pt) m="Movimento%20na%20c%C3%A2mera%20$name" ;; *) m="Motion%20on%20camera%20$name" ;; esac
  get_url "${url%/}/publish?message=$m&tags=rotating_light" && r=0   # ntfy publishes on GET to <topic>/publish
  return $r
}

if [ "$1" = test ]; then notify; exit $?; fi

log "motion on"
quiet=0; last=$(cat $RUN/md_seen 2>/dev/null)
while :; do
  case $(get MD_LEVEL) in high) r=160 ;; low) r=400 ;; *) r=250 ;; esac
  echo $r > $RUN/md_ratio
  s=$(cat $RUN/md_seen 2>/dev/null)
  if [ -n "$s" ] && [ "$s" != "$last" ]; then
    last=$s
    if [ "$(get MD)" = 1 ] && [ "$(up)" -ge $quiet ]; then
      date '+%Y-%m-%d %H:%M' > $RUN/md_last
      if notify; then log "motion: notice sent"; else log "motion"; fi
      quiet=$(( $(up) + 60 ))
    fi
  fi
  sleep 1
done
