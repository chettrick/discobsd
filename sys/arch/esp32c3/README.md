# DiscoBSD on the ESP32-C3

A port of DiscoBSD 2.7 (2.11BSD, via RetroBSD) to the Espressif ESP32-C3 (RISC-V RV32IMC), with user programs
isolated from the kernel by the CPU's PMP. Tested on an ESP32-C3-DevKitM-1 (ESP32-C3-MINI-1 module: 400 KB SRAM,
4 MB flash), where it boots to a multi-user login.

```
DiscoBSD 2.7-current (C3MINI)
cpu: ESP32-C3 (RISC-V RV32IMC), 160 MHz, kernel in SRAM, M/U modes, PMP
oscillator: 40 MHz crystal; tick from SYSTIMER at 100 Hz
phys mem  = 384 kbytes
user mem  = 96 kbytes
root size = 2560 kbytes
swap size = 512 kbytes
Automatic boot in progress (ESP32-C3 flash root, no fsck).
2.11 BSD UNIX (esp32c3) (tty0)
login:
```

## Layout

- `include/`: machparam.h (user data 0x3FCA4000, 208 KB; I-bus offset 0x700000), frame.h, intr.h, setjmp.h, signal.h, types.h, elf_machdep.h.
- `esp32c3/locore.S`: the vectored trap table (mtvec), trap entry with the stack switched through mscratch, context switch, `_start`, icode.
- `esp32c3/trap.c`: system calls (ecall; number in a7, arguments a0-a5), the SYSTIMER tick on CPU interrupt 1, user faults to signals.
- `esp32c3/machdep.c`: watchdogs off, 160 MHz clock (PLL 480 MHz, CPU PLL/3, APB 80 MHz), PMP setup for user mode, `wfi` idle.
- `dev/uart.c` (UART0 console), `dev/flash.c` (block device `fl`: root 2.5 MB at flash 0x40000, swap 512 KB at 0x2C0000),
  `dev/spiflash.c` (SPI1, run at 20 MHz for reliable reads).
- `compile/C3MINI`: Makefile, kernel.ld, ioconf.c, swapunix.c.
- `tools/`: build-user.sh, mkroot.sh, mkrom.sh (kernel image for the ROM, flash 0x0), mkapp.sh (for the ESP-IDF bootloader, no isolation), boardrun.sh.
- `usr.bin/pmptest`: checks that a user program gets SIGSEGV for kernel data, kernel text, the u. area and peripherals.

## Memory map

| Range | Use |
|---|---|
| 0x40380000-0x40393FFF (I-bus) | kernel text (D alias 0x3FC80000-0x3FC93FFF) |
| 0x3FC94000-0x3FC9FFFF | kernel data and bss |
| 0x3FCA0000-0x3FCA17FF | u0 and u areas, kernel stack |
| 0x3FCA4000-0x3FCD7FFF | user process (text runs from the I-bus alias at +0x700000) |
| 0x3FCDE710- | ROM data, not used |

## Boot and memory protection

The kernel is written to flash 0x0 and started directly by the chip's ROM (`tools/mkrom.sh`). The standard ESP-IDF
2nd-stage bootloader also works (`tools/mkapp.sh`, app at 0x10000), but it leaves the PMP locked so that user mode can
access everything; with the ROM start the kernel programs the PMP itself: user code may execute only its own region
(through the I-bus alias) and the 256-byte trap vector table (the C3 fetches vectors with the interrupted mode's
permissions), and read/write only its own D-bus region.

```
esptool --chip esp32c3 write-flash 0x0 unix-rom.bin 0x40000 root.img
```

Console: UART0 at 115200 baud (the DevKitM-1's CP2102N). Flashing and reset use the CP2102N's automatic reset; no
buttons are needed. Run `sync` before power-off.

## Build

Toolchain: Espressif riscv32-esp-elf (GCC 14/15), esptool v5, bmake, and a DiscoBSD/GizmoBSD `fsutil`.

```
cd sys/arch/esp32c3/compile/C3MINI && make && ../../tools/mkrom.sh
sys/arch/esp32c3/tools/build-user.sh
FSUTIL=/path/to/fsutil sys/arch/esp32c3/tools/mkroot.sh root.img
```

## Status

Works: init, rc, getty, login, sh, multi-user, swap, ps, w/who/uptime, tail, about 25 utilities, bsdfetch; PMP
isolation (pmptest 7/7).
Missing: an RTC (the date is wrong), date/expr/grep and most of userland; starting a program takes about 2 s (swap to
flash); flash wear levelling. Floating point is soft-float from libgcc, not yet checked with printf %f.
