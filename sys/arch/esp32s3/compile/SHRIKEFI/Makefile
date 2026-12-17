# ESP32-S3 (Shrike-Fi) kernel, plain Makefile (no tools/bin/config).
S	= ../../../..
A	= ../../..
TC	?= $(HOME)/.platformio/packages/toolchain-xtensa-esp-elf/bin/xtensa-esp32s3-elf-
CC	= $(TC)gcc
SIZE	= $(TC)size
ESPTOOL	?= $(HOME)/.platformio/packages/tool-esptool/esptool
PARAM	= -DSHRIKEFI -DCONS_MAJOR=UART_MAJOR -DCONS_MINOR=0 -DCPU_KHZ=40000 -DBUS_KHZ=40000 \
	  -DNBUF=10 -DNPROC=16 -DUCB_METER $(XPARAM)
CFLAGS	= -std=gnu17 -mabi=call0 -Os -mlongcalls -mtext-section-literals -ffreestanding -fno-builtin -fcommon \
	  -fno-jump-tables -nostdinc -I. -I$S -I$A -I$A/esp32s3/include -I$A/esp32s3/dev \
	  -DKERNEL $(PARAM) -Wall -Wno-unused -Wno-parentheses -Wno-implicit-function-declaration
KERN	= exec_aout exec_conf exec_elf exec_script exec_subr init_main init_sysent kern_clock \
	  kern_descrip kern_exec kern_exit kern_fork kern_mman kern_proc kern_prot kern_prot2 \
	  kern_resource kern_sig kern_sig2 kern_subr kern_synch kern_sysctl kern_time subr_prf \
	  subr_rmap sys_generic sys_inode sys_pipe sys_process syscalls tty tty_subr tty_tty \
	  ufs_alloc ufs_bio ufs_bmap ufs_dsort ufs_fio ufs_inode ufs_mount ufs_namei ufs_subr \
	  ufs_syscalls ufs_syscalls2 vfs_vnops vm_sched vm_swap vm_swp
DEV	= cons mem swap
MD	= clock conf machdep sig_machdep sysctl trap
MDDEV	= uart flash spiflash
OBJS	= $(KERN:=.o) $(DEV:=.o) $(MD:=.o) $(MDDEV:=.o) locore.o libgcc_c0.o ioconf.o swapunix.o

vpath %.c $S/kern $S/dev $A/esp32s3/esp32s3 $A/esp32s3/dev
vpath %.S $A/esp32s3/esp32s3

all: unix.bin
%.o: %.c
	nice -n 19 $(CC) $(CFLAGS) -c $< -o $@
%.o: %.S
	$(CC) $(CFLAGS) -c $< -o $@
unix.elf: $(OBJS) kernel.ld
	sh $S/conf/newvers.sh > vers.c; $(CC) $(CFLAGS) -c vers.c
	$(CC) -mabi=call0 -nostdlib -T kernel.ld -Wl,-Map=unix.map -o $@ $(OBJS) vers.o
	$(SIZE) $@
unix.bin: unix.elf
	$(ESPTOOL) --chip esp32s3 elf2image --flash-size 8MB -o $@ $< >/dev/null
clean:
	rm -f *.o unix.elf unix.bin unix.map vers.c
