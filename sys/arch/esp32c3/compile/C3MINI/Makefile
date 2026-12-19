# ESP32-C3 (ESP32-C3-MINI-1) kernel, plain Makefile (no tools/bin/config).
S	= ../../../..
A	= ../../..
TC	?= $(HOME)/.platformio/packages/toolchain-riscv32-esp/bin/riscv32-esp-elf-
CC	= $(TC)gcc
SIZE	= $(TC)size
ESPTOOL	?= $(HOME)/.platformio/packages/tool-esptool/esptool
SWAPALIGN ?= 4
ARCH	= -march=rv32imc_zicsr_zifencei -mabi=ilp32 -mno-relax
PARAM	= -DC3MINI -DCONS_MAJOR=UART_MAJOR -DCONS_MINOR=0 -DCPU_KHZ=160000 -DBUS_KHZ=80000 \
	  -DNBUF=10 -DNPROC=16 -DUCB_METER -DFL_ROOT_OFF=0x40000 -DFL_ROOT_KB=2560 -DFL_SWAP_KB=512 -DSWAPALIGN=$(SWAPALIGN) -DHAVE_RTC -DTIMEZONE=0 -DDST=0 $(XPARAM)
CFLAGS	= -std=gnu17 $(ARCH) -Os -ffreestanding -fno-builtin -fcommon -msmall-data-limit=0 \
	  -nostdinc -I. -I$S -I$A -I$A/esp32c3/include -I$A/esp32c3/dev \
	  -DKERNEL $(PARAM) -Wall -Wno-unused -Wno-parentheses -Wno-implicit-function-declaration
KERN	= exec_aout exec_conf exec_elf exec_script exec_subr init_main init_sysent kern_clock \
	  kern_descrip kern_exec kern_exit kern_fork kern_mman kern_proc kern_prot kern_prot2 \
	  kern_resource kern_sig kern_sig2 kern_subr kern_synch kern_sysctl kern_time subr_prf \
	  subr_rmap sys_generic sys_inode sys_pipe sys_process syscalls tty tty_subr tty_tty \
	  ufs_alloc ufs_bio ufs_bmap ufs_dsort ufs_fio ufs_inode ufs_mount ufs_namei ufs_subr \
	  ufs_syscalls ufs_syscalls2 vfs_vnops vm_sched vm_swap vm_swp
DEV	= cons mem swap
MD	= clock conf machdep rtc sig_machdep sysctl trap
MDDEV	= uart flash spiflash
OBJS	= $(KERN:=.o) $(DEV:=.o) $(MD:=.o) $(MDDEV:=.o) locore.o ioconf.o swapunix.o

vpath %.c $S/kern $S/dev $A/esp32c3/esp32c3 $A/esp32c3/dev
vpath %.S $A/esp32c3/esp32c3

all: unix.bin
%.o: %.c
	nice -n 19 $(CC) $(CFLAGS) -c $< -o $@
%.o: %.S
	$(CC) $(CFLAGS) -c $< -o $@
unix.elf: $(OBJS) kernel.ld
	sh $S/conf/newvers.sh > vers.c; $(CC) $(CFLAGS) -c vers.c
	$(CC) $(ARCH) -nostdlib -T kernel.ld -Wl,-Map=unix.map -o $@ $(OBJS) vers.o -lgcc
	$(SIZE) $@
unix.bin: unix.elf
	$(ESPTOOL) --chip esp32c3 elf2image --flash-size 4MB -o $@ $< >/dev/null
clean:
	rm -f *.o unix.elf unix.bin unix.map vers.c
