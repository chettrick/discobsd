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

Works: init, rc, getty, login, sh, multi-user, swap, ps, w/who/uptime, tail, date, grep, time, reboot, about 30
utilities, bsdfetch; PMP isolation (pmptest 7/7); time of day kept across `reboot` (RTC timer).
Missing: expr and most of userland; flash wear levelling. Floating point is soft-float from libgcc, not yet checked
with printf %f.

## Program start time and the flash

Only one user process is in RAM at a time, so a shell command costs swap traffic: `fork` writes a copy of the shell,
the shell is swapped out while the child runs, and swapped back in after it. On SPI NOR flash the cost is the 4 KB
sector erase (about 45 ms each). `flstat` (sysctl `machdep.flash`) shows reads, writes, erases and their times.

- Swap areas are rounded to 4 KB and start on a sector (`SWAPALIGN=4`), so the shell's unchanged text lands on
  identical sectors and is skipped by the write-compare.
- A sector that only needs 1 -> 0 bit changes is programmed without an erase.
- Erase-ahead: a swap sector that needed an erase is erased again while the CPU is idle once it is free, so the
  next swap-out only programs it (`flstat -e 0|1`).
- Reads use FAST_READ at 40 MHz when a 64 KB read check at boot passes (`flstat -t`, `flstat -f 0|1`);
  read-modify-write of a sector always reads at 20 MHz.
- The tick counts SYSTIMER periods, so time does not fall behind while interrupts are off during an erase.

Measured on the board (160 MHz, host-timed from sending the command to the next prompt, 1 s pause before each
command as when typing; warm, median of the last three):

| command | before | after |
|---|---|---|
| /bin/echo hi | 0.56 s | 0.25-0.47 s |
| ls /bin | 0.65 s | 0.35 s |
| ps | 0.66 s | 0.37 s |
| date | - | 0.35 s |
| grep root /etc/passwd | - | 0.50 s |

Commands sent back to back (no idle time for erase-ahead) take about 0.5 s. Per `/bin/echo` the swap writes are
about 120 KB; most of the remaining time is still sector erases.

## Time of day

The RTC timer runs from the RTC slow clock and keeps counting through software resets. RTC_CNTL_STORE1 holds the
slow clock period (calibrated against the crystal at first boot), STORE2/3 the Unix time at RTC count 0, as in
ESP-IDF. Setting the time (`date yymmddhhmm.ss`) updates them, and the kernel restores the time at boot. A power-on
or EN-pin reset clears the RTC, so after that the time is the file system time until `date` is set again. Time is
UTC (`/etc/localtime`); set TZ for another zone.
