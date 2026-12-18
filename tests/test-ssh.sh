#!/bin/bash
# Logs in to the camera's dropbear (qemu-arm) with a key and checks it never asks for a syscall kernel 3.3 lacks.
# dropbear starts itself again for each connection, so the trace goes in the environment, not in an option.
# Run as root in Linux with qemu-arm and openssh-client: bash tests/test-ssh.sh [dropbearmulti]
B=$(realpath "${1:-$(dirname "$0")/../dist/bin/dropbearmulti}"); T=$(mktemp -d /root/t.XXXX); trap 'kill $P 2>/dev/null; pkill -f "$T" 2>/dev/null; rm -rf $T' EXIT
cp "$B" $T/db; chmod 755 $T/db; mkdir $T/keys; ssh-keygen -q -t ed25519 -N '' -f $T/k; ssh-keygen -q -t ed25519 -N '' -f $T/other
tr '\n' '\r' < $T/k.pub > $T/keys/authorized_keys; echo >> $T/keys/authorized_keys; chmod 600 $T/keys/authorized_keys   # Windows line end
qemu-arm $T/db dropbearkey -t ed25519 -f $T/host >/dev/null 2>&1
QEMU_STRACE=1 qemu-arm $T/db dropbear -F -r $T/host -p 127.0.0.1:2299 -D $T/keys -j -k 2>$T/log & P=$!
sleep 2; S="-p 2299 -o BatchMode=yes -o IdentitiesOnly=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o LogLevel=ERROR -o ConnectTimeout=15"
bad=0; ok() { if [ "$(printf %s "$1" | grep -ac "$2\$")" = 1 ]; then echo "ok   $3"; else echo "FAIL $3: $(printf %s "$1" | tail -n 3)"; bad=1; fi; }   # the trace may come glued before the answer
ok "$(ssh $S -i $T/k root@127.0.0.1 'echo in' 2>&1)" in "key login, command"
ok "$(ssh $S -tt -i $T/k root@127.0.0.1 'echo in' 2>&1 | tr -d '\r')" in "key login, terminal"
ssh $S -i $T/other root@127.0.0.1 true >/dev/null 2>&1; ok $? 255 "unknown key refused"
n=$(grep -aoE ' (statx|[a-z_0-9]*time64[a-z_0-9]*|clock_nanosleep_time64|getrandom)\(' $T/log | sort | uniq -c | tr '\n' ' '); echo "new syscalls: ${n:-none}"
grep -aqE ' (statx|[a-z_0-9]*time64[a-z_0-9]*)\(' $T/log && bad=1
[ $bad = 0 ] && echo "ALL OK"; exit $bad
