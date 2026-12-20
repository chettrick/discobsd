#!/bin/sh
# mkapp.sh : unix.elf -> unix-app.bin for the ESP-IDF 2nd-stage bootloader (app record in DROM + IROM stub), flash at 0x10000
set -e
K=$(cd "$(dirname "$0")/../compile/C3MINI" && pwd); W=${TMPDIR:-/tmp}/esp32c3-app; mkdir -p $W
T=${CROSS:-$HOME/.platformio/packages/toolchain-riscv32-esp/bin/riscv32-esp-elf}; E=${ESPTOOL:-$HOME/.platformio/packages/tool-esptool/esptool}
python3 -I - $W <<'P'
import struct, sys
w = sys.argv[1]
d = struct.pack('<IIII', 0xABCD5432, 0, 0, 0) + b'2.11BSD'.ljust(32, b'\0') + b'retrobsd-esp32c3'.ljust(32, b'\0') \
  + b'00:00:00'.ljust(16, b'\0') + b'Dec 17 2026'.ljust(16, b'\0') + b'none'.ljust(32, b'\0') + bytes(32) \
  + struct.pack('<HHB3x', 0, 199, 16) + bytes(72)
open(w + '/desc.bin', 'wb').write(d); open(w + '/stub.bin', 'wb').write(bytes([0x6f, 0, 0, 0]) * 4)
P
$T-objcopy --add-section .flash.appdesc=$W/desc.bin --set-section-flags .flash.appdesc=alloc,load,readonly,data --change-section-address .flash.appdesc=0x3C000020 \
  --add-section .flash.text=$W/stub.bin --set-section-flags .flash.text=alloc,load,readonly,code --change-section-address .flash.text=0x42000020 $K/unix.elf $W/unix-app.elf 2>/dev/null
$E --chip esp32c3 elf2image --flash-size 4MB -o $K/unix-app.bin $W/unix-app.elf >/dev/null
echo "$K/unix-app.bin $(stat -c %s $K/unix-app.bin) bytes"
