#!/bin/sh
# Build flash image (kernel at 0x0, optional root fs at 0x100000) and boot it in QEMU.
W=${W:-${TMPDIR:-/tmp}}
E=${ESPTOOL:-esptool}
Q=${QEMU:-qemu-system-xtensa}
ROOT=${ROOT:-}
if [ -n "$ROOT" ]; then
	$E --chip esp32s3 merge-bin --pad-to-size 8MB -o $W/flash.bin 0x0 unix.bin 0x100000 $ROOT >/dev/null
else
	$E --chip esp32s3 merge-bin --pad-to-size 8MB -o $W/flash.bin 0x0 unix.bin >/dev/null
fi
timeout ${T:-10} nice -n 19 $Q -display none -machine esp32s3 -serial ${SERIAL:-file:$W/q.log} \
	-drive file=$W/flash.bin,if=mtd,format=raw ${QARGS}
