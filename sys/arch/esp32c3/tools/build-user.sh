#!/bin/sh
# Rebuild libc, crt0 and the userland programs that go into the flash root.
cd "$(dirname "$0")/../../../.."
export MACHINE=esp32c3 MACHINE_ARCH=riscv
L=${TMPDIR:-/tmp}
(cd lib/libc && rm -f ../libc.a && nice -n 19 make >$L/libc.log 2>&1) || echo "libc FAILED"
(cd lib/startup-${MACHINE_ARCH} && nice -n 19 make >/dev/null 2>&1)
for d in ${PROGS:-sbin/init bin/sh bin/ls bin/echo bin/cat bin/ps bin/mkdir bin/rm bin/pwd bin/stty bin/sync bin/df bin/hostname bin/cp bin/mv bin/ln bin/kill bin/test bin/chmod bin/sleep bin/ed bin/date2 bin/expr libexec/getty usr.bin/login usr.bin/tail usr.bin/w usr.bin/who usr.bin/bsdfetch usr.bin/pmptest usr.bin/grep usr.bin/flstat usr.bin/time usr.sbin/update sbin/reboot}; do
	n=$(basename $d); [ $n = date2 ] && n=date
	(cd $d && rm -f $n && nice -n 19 make $n >$L/b.$n.log 2>&1)
	if [ -f $d/$n ] && file $d/$n | grep -q ELF; then echo "OK $n"; else echo "FAIL $n: $(grep -m2 -E 'undefined|error' $L/b.$n.log | cut -c1-160)"; fi
done
