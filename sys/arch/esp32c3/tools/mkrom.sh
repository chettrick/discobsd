#!/bin/sh
# ROM-direct image: the C3 boot ROM loads the kernel from flash 0x0 with no
# second-stage bootloader, so PMP is left unlocked for U-mode isolation.
K=$(cd "$(dirname "$0")/../compile/C3MINI" && pwd)
E=${ESPTOOL:-$HOME/.platformio/packages/tool-esptool/esptool}
$E --chip esp32c3 elf2image --flash-mode dio --flash-freq 40m --flash-size 4MB -o $K/unix-rom.bin $K/unix.elf >/dev/null && ls -l $K/unix-rom.bin
