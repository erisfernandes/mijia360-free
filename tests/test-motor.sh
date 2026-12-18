#!/bin/sh
# start.sh pan and center with a fake motor that counts like the driver (0-31) and tells when it was pushed past an end
# Usage (WSL, as root): sh tests/test-motor.sh
cd "$(dirname "$0")/.."; T=$(mktemp -d); mkdir -p $T/bin; cp src/start.sh $T/
cat > $T/bin/motor <<'M'
#!/bin/sh
# like the driver: counts 0-31 only; the real head (file p) turns 0-60 and stops at the ends
d=${0%/*}; read h < $d/h; read v < $d/v; read p < $d/p
case $1 in h) echo $2 >> $d/seen; h=$((h + $2)); p=$((p + $2)); [ $h -lt 0 ] && h=0; [ $h -gt 31 ] && h=31; [ $p -lt 0 ] && p=0; [ $p -gt 60 ] && p=60; echo $h > $d/h; echo $p > $d/p ;; v) v=$((v + $2)); echo $v > $d/v ;; esac
echo "h=$h v=$v"
M
printf '#!/bin/sh\necho "$@" >> %s/nvram.log\n' $T > $T/bin/nvram; chmod +x $T/bin/*; export PATH=$T/bin:$PATH XF=$T
sed -i "s#^XF=.*#XF=$T#; s#^export PATH=.*##" $T/start.sh
bad=0; ok() { [ "$1" = "$2" ] && echo "ok   $3" || { echo "FAIL $3: got $1, wanted $2"; bad=1; }; }
go() { echo $1 > $T/bin/p; echo $(($1 > 31 ? 31 : $1)) > $T/bin/h; echo 3 > $T/bin/v; : > $T/bin/seen; shift; busybox sh $T/start.sh "$@" >/dev/null 2>&1; }
mkdir -p /tmp/xf; RUN=/tmp/xf
for s in 0 30 45 60; do rm -f $RUN/hpos; go $s center; ok "$(cat $T/bin/p) $(cat $T/bin/v)" "26 7" "center from $s (the driver says $(($s > 31 ? 31 : $s)))"
  ok "$(grep -c -- -6 $T/bin/seen)" 10 "center from $s: short pushes"; done
go 30 pan 99; ok "$(cat $T/bin/p) $(cat $RUN/hpos)" "60 60" "right: stops at the end"
go 60 pan 4; ok "$(cat $T/bin/seen)" "" "at the end: does not push"
go 30 pan -99; ok "$(cat $T/bin/p) $(cat $RUN/hpos)" "0 0" "left: stops at the end"
rm -f $RUN/hpos; go 50 pan -4; ok "$(cat $T/bin/p)" 22 "position unknown: centers first, then moves"
echo CENTER=20 > $T/config.txt; rm -f $RUN/hpos; go 45 center; ok "$(cat $T/bin/p)" 20 "center: the owner's front (CENTER=)"
echo CENTER=x > $T/config.txt; rm -f $RUN/hpos; go 45 center; ok "$(cat $T/bin/p)" 26 "center: a bad CENTER= is ignored"; rm $T/config.txt
rm -r $T; [ $bad = 0 ] && echo "ALL OK"; exit $bad
