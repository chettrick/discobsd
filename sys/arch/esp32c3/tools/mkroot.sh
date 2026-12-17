#!/bin/sh
# Build the root file system image for the flash partition (fl0, 5 MB at 0x100000).
set -e
SRC=$(cd "$(dirname "$0")/../../../.." && pwd)
FSUTIL=${FSUTIL:?set FSUTIL to a DiscoBSD/GizmoBSD fsutil binary}
OUT=${1:-${TMPDIR:-/tmp}/esp32s3-root.img}
ST=${TMPDIR:-/tmp}/esp32s3-rootstage
rm -rf $ST; mkdir -p $ST/bin $ST/sbin $ST/etc $ST/usr/sbin $ST/usr/libexec $ST/usr/bin
for p in sh ls echo cat ps mkdir rm pwd stty sync df hostname cp mv ln kill test chmod sleep ed date expr; do
	[ -f $SRC/bin/$p/$p ] && cp $SRC/bin/$p/$p $ST/bin/
done
cp $SRC/sbin/init/init $ST/sbin/
for p in getty; do [ -f $SRC/libexec/$p/$p ] && cp $SRC/libexec/$p/$p $ST/usr/libexec/ || true; done
for p in login tail w who bsdfetch pmptest; do [ -f $SRC/usr.bin/$p/$p ] && cp $SRC/usr.bin/$p/$p $ST/usr/bin/ || true; done
[ -f $ST/usr/bin/w ] && cp $ST/usr/bin/w $ST/usr/bin/uptime
for p in update; do [ -f $SRC/usr.sbin/$p/$p ] && cp $SRC/usr.sbin/$p/$p $ST/usr/sbin/ || true; done
cp $SRC/sys/arch/esp32c3/rootfs/etc/* $ST/etc/
M=${TMPDIR:-/tmp}/esp32s3-manifest
{
cat <<'H'
default
owner 0
group 0
dirmode 0775
filemode 0664
dir /bin
dir /sbin
dir /dev
dir /etc
dir /tmp
dir /usr
dir /usr/bin
dir /usr/sbin
dir /usr/libexec
dir /root
dir /var
dir /var/run
dir /var/log
bdev /dev/fl0a
major 0
minor 0
mode 0640
bdev /dev/fl0b
major 0
minor 1
mode 0640
bdev /dev/swap
major 4
minor 64
mode 0640
cdev /dev/console
major 0
minor 0
mode 0600
cdev /dev/mem
major 1
minor 0
mode 0640
cdev /dev/kmem
major 1
minor 1
mode 0640
cdev /dev/null
major 1
minor 2
mode 0666
cdev /dev/zero
major 1
minor 3
mode 0666
cdev /dev/tty
major 2
minor 0
mode 0666
cdev /dev/stdin
major 3
minor 0
cdev /dev/stdout
major 3
minor 1
cdev /dev/stderr
major 3
minor 2
cdev /dev/temp0
major 4
minor 0
mode 0600
cdev /dev/tty0
major 6
minor 0
mode 0600
default
filemode 0755
H
(cd $ST && find bin sbin usr -type f | sort | sed 's|^|file /|')
printf "default\nfilemode 0644\n"
(cd $ST && find etc -type f | sort | sed 's|^|file /|')
} > $M
rm -f $OUT
$FSUTIL --new --size=${ROOTKB:-5120} --manifest=$M $OUT $ST
ls -l $OUT
