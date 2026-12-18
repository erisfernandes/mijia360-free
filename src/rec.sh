#!/bin/sh
# Recording to the card. Every 5 s this decides whether to record and tells the video server through
# /tmp/xf/rec ("high <folder> <local time>"); camwatch writes MP4 pieces of 5 minutes (src/mp4.h) named by that time.
# REC: always | schedule (REC_FROM to REC_TO, whole hours, may cross midnight) | motion (until 30 s after the last one).
# The oldest pieces go first when the card has less than REC_FREE% free (default 10), and pieces older than
# REC_DAYS days go too (0 or empty: kept until space runs out).
CONF=${CONF:-$(cd "$(dirname "$0")" && pwd)/config.txt}
XF=$(cd "$(dirname "$0")" && pwd)
DIR=${XF%/*}/recordings
RUN=/tmp/xf
get() { sed -n "s/^$1=//p" "$CONF" 2>/dev/null | tr -d '\r' | head -n 1; }
log() { echo "$(TZ=UTC0 date '+%Y-%m-%d %H:%M:%S') $*" >> $RUN/log; }
up() { cut -d. -f1 /proc/uptime; }

want() {
  case $(get REC) in
    always) return 0 ;;
    schedule)
      h=$(date +%H); h=${h#0}; a=$(get REC_FROM); b=$(get REC_TO); a=${a:-0}; b=${b:-0}
      if [ $a -le $b ]; then [ $h -ge $a ] && [ $h -lt $b ]; else [ $h -ge $a ] || [ $h -lt $b ]; fi ;;
    motion) s=$(cat $RUN/md_seen 2>/dev/null); [ -n "$s" ] && [ $(( $(up) - s )) -lt 30 ] ;;
    *) return 1 ;;
  esac
}

days() { # days since 1970 for Y M D, in shell arithmetic: the camera's date may not take -d (civil-to-days)
  y=$1; m=${2#0}; d=${3#0}; [ $m -le 2 ] && y=$((y - 1))
  era=$((y / 400)); yoe=$((y - era * 400)); mp=$(( (m + 9) % 12 ))
  echo $(( era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + (153 * mp + 2) / 5 + d - 1 - 719468 ))
}

old_days() { # removes pieces older than REC_DAYS; the name starts with the day, so the sorted list is date order
  k=$(get REC_DAYS); [ -n "$k" ] && [ "$k" -gt 0 ] 2>/dev/null || return 0
  now=$(date +%s); [ "$now" -gt 1700000000 ] || return 0   # clock not set yet
  today=$((now / 86400))   # the clock runs in local time, like the names
  for f in "$DIR"/*.mp4; do
    [ -f "$f" ] || continue
    n=${f##*/}; day=${n%%_*}; y=${day%%-*}; r=${day#*-}
    case $y${r%%-*}${r#*-} in *[!0-9]*|'') continue ;; esac
    [ $((today - $(days $y ${r%%-*} ${r#*-}))) -gt $k ] || break   # the first one not older ends it
    rm -f "$f" && log "recording: removed $n (older than $k days)"
  done
}

room() { # removes the oldest pieces while less than REC_FREE% of the card is free
  pc=$(get REC_FREE); case $pc in 5|10|20|30) ;; *) pc=10 ;; esac
  while :; do
    set -- $(df -k "$DIR" 2>/dev/null | tail -n 1)
    [ -n "$4" ] && [ "$2" -gt 0 ] && [ $(( $4 * 100 )) -lt $(( $2 * pc )) ] || return 0
    old=$(ls "$DIR"/*.mp4 2>/dev/null | head -n 1)
    [ -n "$old" ] || return 0
    rm -f "$old" && log "recording: removed $old to free space"
  done
}

trap 'rm -f $RUN/rec; exit 0' TERM INT
mkdir -p "$DIR" || { log "recording off: no card"; exit 0; }
on=; t=0
while :; do
  if want; then
    q=high   # one stream on this camera
    echo "$q $DIR $(date +%Y-%m-%d_%H-%M-%S)" > $RUN/rec.new && mv $RUN/rec.new $RUN/rec
    [ -n "$on" ] || { log "recording on ($q)"; on=1; }
  elif [ -n "$on" ]; then rm -f $RUN/rec; log "recording off"; on=; fi
  t=$((t + 1)); [ $((t % 12)) = 1 ] && { old_days; room; }   # once a minute, recording or not
  sleep 5
done
