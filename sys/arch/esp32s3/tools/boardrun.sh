#!/bin/sh
# boardrun.sh [LOG] : flash unix-app.bin at 0x10000, reset, capture the console (40 s or until login:), try a few commands
K=$(cd "$(dirname "$0")/../compile/SHRIKEFI" && pwd); E=${ESPTOOL:-esptool}; P=${PORT:-/dev/ttyACM0}; R=${TMPDIR:-/tmp}
for b in 460800 115200; do $E --chip esp32s3 --port $P -b $b write-flash 0x10000 $K/unix-app.bin > $R/board-flash.log 2>&1 && break; done
grep -q verified $R/board-flash.log || { echo FLASH FAILED; tail -3 $R/board-flash.log; exit 1; }
for i in 1 2 3 4 5 6 7 8 9 10; do [ -e $P ] && break; sleep 1; done; sleep 1
python3 -I - $P <<'P' | tee ${1:-$R/board-boot.log}
import serial, sys, time
s = serial.Serial(sys.argv[1], 115200, timeout=.3); s.dtr = False; s.rts = True; time.sleep(.1); s.rts = False
o = b''; e = time.time() + 40
while time.time() < e:
    o += s.read(4096)
    if b'login:' in o or b'halted' in o: break
print(o.decode(errors='replace').replace('\r', '')[-2500:])
if b'login:' in o:
    for c in [b'root', b'uname -a', b'ps', b'df', b'ls /bin']:
        s.write(c + b'\r'); time.sleep(3); print(s.read(4096).decode(errors='replace').replace('\r', ''))
P
