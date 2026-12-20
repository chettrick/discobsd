# DiscoBSD on the ESP32-S3

A port of DiscoBSD 2.7 (2.11BSD, via RetroBSD) to the Espressif ESP32-S3 (Xtensa LX7).
It boots to a multi-user login on a Vicharak Shrike-Fi board (ESP32-S3FN8: 512 KB SRAM, 8 MB flash, no PSRAM),
and in Espressif's QEMU.

```
DiscoBSD 2.7-current (SHRIKEFI)
cpu: ESP32-S3 (Xtensa LX7), kernel in SRAM, call0 ABI
phys mem  = 512 kbytes
user mem  = 192 kbytes
root size = 5120 kbytes
swap size = 1024 kbytes
2.11 BSD UNIX (shrikefi) (console)
login:
```

## Layout

- `include/`: machparam.h (user data 0x3FCC0000, 192 KB, MAXMEM = the whole region; HZ 100; I-bus offset 0x6F0000), intr.h, frame.h, types.h, signal.h, elf_machdep.h.
- `esp32s3/locore.S`: vectors (VECBASE), trap save and restore, `_start`, setjmp/longjmp/resume, icode.
- `esp32s3/trap.c`: system calls (number in a8, arguments a2-a7, result a2/a3, error flag a9), the CCOMPARE0 tick, user faults to signals.
  A kernel fault is first dumped raw to the UART0 FIFO (EXCCAUSE, EPC1, EXCVADDR), then printed.
- `esp32s3/machdep.c`: start-up, watchdogs off, idle (waiti), copyin/copyout, `user_text_sync()`.
- `dev/uart.c`: UART0 console tty. `dev/flash.c`: block device `fl`, minor 0 = root (5 MB at flash 0x100000), minor 1 = swap (1 MB after it),
  4 KB read-modify-write. `dev/spiflash.c`: SPI flash access.
- `compile/SHRIKEFI`: Makefile, kernel.ld, ioconf.c, swapunix.c, run.sh (QEMU).
- `rootfs/etc`: the files for /etc. Accounts for testing: root (no password) and guest (password esp32).
- `tools/`: build-user.sh (libc, crt0 and the programs), mkroot.sh (root image), mkapp.sh (kernel image for the bootloader), boardrun.sh (flash and capture a boot).

Changes outside this directory:
- kern/exec_elf.c: accepts a 2-segment ELF (text at the I-bus alias, data at the D-bus address) and calls `user_text_sync()`.
- kern/exec_subr.c, sys_pipe.c, sys_process.c: `__xtensa__` branches.
- kern/subr_prf.c, libc execl/execle/execlp/execvp, doprnt: real varargs (call0 passes arguments in registers).
- kern/vm_swap.c, init_main.c: call `user_text_sync()`.
- kern/kern_sysctl.c: `hw.usermem` returns MAXMEM.
- share/mk/sys.mk: an xtensa target (MACHINE=esp32s3 MACHINE_ARCH=xtensa). lib/libc/xtensa, lib/startup-xtensa, lib/elf32-xtensa.ld.
- usr.bin/bsdfetch: system readings beside the BSD daemon (`-p` for no colour).

## Memory map

| Range | Use |
|---|---|
| 0x40378000-0x4038FFFF (I-bus) | kernel text, 96 KB region |
| 0x3FCA0000-0x3FCAFFFF | extra bss, u0 and u areas, kernel stack |
| 0x3FCB0000-0x3FCBFFFF | kernel data and bss |
| 0x3FCC0000-0x3FCEFFFF | user process (text runs from the I-bus alias at +0x6F0000) |
| 0x3FCF0000-0x3FCFFFFF | not used: the ESP-IDF bootloader gives SRAM2 to the data cache |

## Build

Toolchain: Espressif xtensa-esp-elf (GCC 15.2, call0 ABI), esptool v5, bmake, and a DiscoBSD/GizmoBSD `fsutil` for the root image.

```
cd sys/arch/esp32s3/compile/SHRIKEFI && make          # kernel: unix.elf
sys/arch/esp32s3/tools/build-user.sh                  # libc and programs
FSUTIL=/path/to/fsutil sys/arch/esp32s3/tools/mkroot.sh root.img
sys/arch/esp32s3/tools/mkapp.sh                       # unix-app.bin for the bootloader
```

## Flash (real board)

The chip's ROM will not load the kernel straight from 0x0 (it refuses the data segment at 0x3FCB0000), so a standard ESP-IDF
2nd-stage bootloader starts it. `mkapp.sh` adds the `esp_app_desc_t` (in DROM) and a small IROM segment that the bootloader needs.

```
esptool --chip esp32s3 write-flash 0x0 bootloader.bin 0x8000 partitions.bin 0xe000 boot_app0.bin \
        0x10000 unix-app.bin 0x100000 root.img
```

The bootloader and partition table (app at 0x10000) can come from any Arduino-ESP32 or ESP-IDF build for the ESP32-S3.
Console: UART0 at 115200 baud (USB-serial bridge on the Shrike-Fi). Run `sync` before power-off.

## QEMU

`ROOT=root.img SERIAL=stdio ./run.sh` in compile/SHRIKEFI (Espressif qemu-system-xtensa, `-machine esp32s3`).
QEMU models IRAM and DRAM as separate memories and has no data cache in SRAM2; the real chip differs in both.

## Status

Works: init, rc, getty, login, sh, multi-user, swap, about 25 utilities and bsdfetch.
Missing: floating point (no call0 soft-float in the toolchain), `ps` (/dev/kmem), uname/date and most of userland, an RTC, flash wear levelling.
