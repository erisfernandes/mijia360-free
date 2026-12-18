#!/bin/bash
# video.c on the computer: the real binary and the camera's own libc under qemu-arm, with a fake libgm.so.
# Needs the toolchain, /opt/m360root (see build-video.sh), qemu-arm and ffmpeg. Run in WSL as root.
D=$(cd "$(dirname "$0")/.." && pwd); T=$(mktemp -d); trap 'kill $V $S 2>/dev/null; rm -rf "$T"' EXIT
bash "$D/scripts/build/build-video.sh" || exit 1
G=/opt/xtool/armv5-eabi--uclibc--stable-2024.05-1/bin/arm-linux-gcc; L=/opt/m360root/lib
mkdir $T/l; cp -a $L/*.so* $T/l/; rm $T/l/libgm.so
$G -Os -w -shared -fPIC -nostdlib -Wl,--hash-style=sysv -o $T/l/libgm.so "$D/tests/fake-libgm.c" $L/libc.so.0 -lgcc -Wl,--allow-shlib-undefined || exit 1
mkdir $T/root; ln -s $T/l $T/root/lib
ffmpeg -v error -f lavfi -i testsrc2=s=1280x720:r=15:d=8 -c:v libx264 -profile:v baseline -g 60 -b:v 4M -x264-params aud=1 -bsf:v h264_mp4toannexb $T/t.h264 || exit 1
export FAKE_H264=$T/t.h264
bad=0; ok() { if [ "$1" = "$2" ]; then echo "ok   $3"; else echo "FAIL $3: got [$1], wanted [$2]"; bad=1; fi; }
IP=$(hostname -I | awk '{print $1}'); P=5540; U=/full
HA1=$(printf 'eris:mijia360-free:test1234' | md5sum | cut -d' ' -f1)
qemu-arm -L $T/root /tmp/video -p $P -a eris:$HA1 2>$T/log & V=$!
sleep 6
probe() { timeout 20 ffprobe -v error -rtsp_transport ${2:-tcp} -select_streams v -show_entries stream=codec_name,width,height -of csv=p=0 "$1" 2>&1 | tail -1; }
ok "$(probe rtsp://127.0.0.1:$P$U)" h264,1280,720 "camera itself, no password"
ok "$(probe rtsp://eris:test1234@$IP:$P$U)" h264,1280,720 "network, right password"
probe rtsp://eris:wrong@$IP:$P$U | grep -q 401; ok $? 0 "network, wrong password refused"
probe rtsp://$IP:$P$U | grep -q 401; ok $? 0 "network, no password refused"
probe rtsp://127.0.0.1:$P/other | grep -q 404; ok $? 0 "unknown address refused"
(timeout 60 ffmpeg -v error -rtsp_transport tcp -i rtsp://eris:test1234@$IP:$P$U -t 12 -f null - 2>$T/a) & A=$!
timeout 60 ffmpeg -v error -rtsp_transport tcp -i rtsp://127.0.0.1:$P$U -t 12 -c copy -y $T/b.mp4 2>$T/b; wait $A
ok "$(cat $T/a $T/b | head -3)" "" "two viewers for 12 s, no decode error"
N=$(ffprobe -v error -count_packets -show_entries stream=nb_read_packets -of csv=p=0 $T/b.mp4); [ "$N" -ge 160 ] && [ "$N" -le 200 ]; ok $? 0 "frame rate near 15 ($N frames)"
ffmpeg -v error -i $T/b.mp4 -f null - 2>$T/c; ok "$(head -2 $T/c)" "" "saved video decodes clean"
# a viewer that stops reading must not hold the others
python3 - $P <<'PY' & S=$!
import socket,sys,time
s=socket.create_connection(('127.0.0.1',int(sys.argv[1]))); s.setsockopt(socket.SOL_SOCKET,socket.SO_RCVBUF,4096)
u='rtsp://127.0.0.1/full'
for i,(m,h) in enumerate((('DESCRIBE',''),('SETUP','Transport: RTP/AVP/TCP;unicast;interleaved=0-1\r\n'),('PLAY',''))):
    s.sendall(f'{m} {u} RTSP/1.0\r\nCSeq: {i}\r\n{h}\r\n'.encode()); s.recv(2048)
time.sleep(60)
PY
sleep 5; timeout 40 ffmpeg -v error -rtsp_transport tcp -i rtsp://127.0.0.1:$P$U -t 8 -c copy -y $T/d.mp4 2>/dev/null
N=$(ffprobe -v error -count_packets -show_entries stream=nb_read_packets -of csv=p=0 $T/d.mp4); [ "$N" -ge 100 ]; ok $? 0 "a stuck viewer does not hold the others ($N frames)"
# garbage and oversized requests
python3 - $P <<'PY'
import socket,sys,os
for d in (b'PLAY rtsp://x/full RTSP/1.0\r\nCSeq: 1\r\n\r\n',b'A'*9000,os.urandom(5000),b'$\0\xff\xff'+b'x'*5000,b'\r\n\r\n'*400,b'DESCRIBE rtsp://'+b'a'*3000+b' RTSP/1.0\r\n\r\n'):
    try:
        s=socket.create_connection(('127.0.0.1',int(sys.argv[1]))); s.settimeout(1); s.sendall(d); s.recv(999)
    except OSError: pass
PY
ok "$(probe rtsp://127.0.0.1:$P$U)" h264,1280,720 "still up after broken requests"
kill -TERM $V; qemu-arm -L $T/root /tmp/video -p $P 2>$T/log2 & V2=$!
wait $V; ok $? 0 "stops cleanly"; V=$V2; sleep 6
ok "$(probe rtsp://$IP:$P$U)" h264,1280,720 "new copy takes over the port"
kill $V; wait $V; cat $T/log $T/log2
[ $bad = 0 ] && echo "ALL OK" || exit 1
