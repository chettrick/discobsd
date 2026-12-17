/*
 * ESP32-S3 (Xtensa LX7) low-level code for the 2.11BSD kernel, call0 ABI,
 * no register windows (PS.WOE = 0).  User code runs with PS.UM = 1, the
 * kernel with PS.UM = 0, so traps from user mode arrive at the user vector
 * and traps in the kernel at the kernel vector.
 */
#include <machine/intr.h>

#define	USIZE		3072
#define	P_ADDR_OFF	60		/* offsetof(struct proc, p_addr), checked in machdep.c */
#define	UBASE		0x3FCC0000	/* USER_DATA_START (D-bus) */
#define	IRAM_OFFSET	0x006F0000

#define	TF_PC		64
#define	TF_PS		68
#define	TF_SAR		72
#define	TF_LBEG		76
#define	TF_LEND		80
#define	TF_LCOUNT	84
#define	TF_EXCCAUSE	88
#define	TF_EXCVADDR	92
#define	TFSZ		96

	.section .vectors, "ax"
	.align	1024
	.global	_vector_table
_vector_table:
	.org	0x000			/* window vectors: unused, WOE = 0 */
	j	.
	.org	0x180			/* level 2..5, debug, NMI: unused */
	j	.
	.org	0x1c0
	j	.
	.org	0x200
	j	.
	.org	0x240
	j	.
	.org	0x280
	j	.
	.org	0x2c0
	j	.
	.org	0x300			/* KernelExceptionVector */
	wsr.excsave1 a0
	j	kernel_trap_entry
	.org	0x340			/* UserExceptionVector */
	wsr.excsave1 a0
	j	user_trap_entry
	.org	0x3c0			/* DoubleExceptionVector */
	j	.

	.text
	.literal_position
	.align	4
user_trap_entry:
	movi	a0, _estack - TFSZ	/* kernel stack: top of the u. area */
	s32i	a1, a0, 4
	mov	a1, a0
	rsr.excsave1 a0
	s32i	a0, a1, 0
	j	save_rest

	.align	4
kernel_trap_entry:
	addi	a1, a1, -TFSZ
	s32i	a0, a1, 0
	addi	a0, a1, TFSZ
	s32i	a0, a1, 4
save_rest:
	s32i	a2, a1, 8
	s32i	a3, a1, 12
	s32i	a4, a1, 16
	s32i	a5, a1, 20
	s32i	a6, a1, 24
	s32i	a7, a1, 28
	s32i	a8, a1, 32
	s32i	a9, a1, 36
	s32i	a10, a1, 40
	s32i	a11, a1, 44
	s32i	a12, a1, 48
	s32i	a13, a1, 52
	s32i	a14, a1, 56
	s32i	a15, a1, 60
	rsr.sar	a2
	s32i	a2, a1, TF_SAR
	rsr.epc1 a2
	s32i	a2, a1, TF_PC
	rsr.ps	a2
	s32i	a2, a1, TF_PS
	rsr.lbeg a2
	s32i	a2, a1, TF_LBEG
	rsr.lend a2
	s32i	a2, a1, TF_LEND
	rsr.lcount a2
	s32i	a2, a1, TF_LCOUNT
	rsr.exccause a2
	s32i	a2, a1, TF_EXCCAUSE
	rsr.excvaddr a2
	s32i	a2, a1, TF_EXCVADDR
	movi	a2, 0
	wsr.lcount a2
	movi	a2, 1			/* leave exception mode, mask level 1 */
	wsr.ps	a2
	rsync
	mov	a2, a1
	call0	trap
	/* return from the trap */
	movi	a2, PS_EXCM | 3
	wsr.ps	a2
	rsync
	l32i	a2, a1, TF_SAR
	wsr.sar	a2
	l32i	a2, a1, TF_LBEG
	wsr.lbeg a2
	l32i	a2, a1, TF_LEND
	wsr.lend a2
	l32i	a2, a1, TF_LCOUNT
	wsr.lcount a2
	l32i	a2, a1, TF_PC
	wsr.epc1 a2
	l32i	a2, a1, TF_PS
	movi	a3, PS_EXCM
	or	a2, a2, a3
	wsr.ps	a2
	rsync
	l32i	a0, a1, 0
	l32i	a2, a1, 8
	l32i	a3, a1, 12
	l32i	a4, a1, 16
	l32i	a5, a1, 20
	l32i	a6, a1, 24
	l32i	a7, a1, 28
	l32i	a8, a1, 32
	l32i	a9, a1, 36
	l32i	a10, a1, 40
	l32i	a11, a1, 44
	l32i	a12, a1, 48
	l32i	a13, a1, 52
	l32i	a14, a1, 56
	l32i	a15, a1, 60
	l32i	a1, a1, 4
	rfe

/*
 * Kernel entry from the ROM bootloader.
 */
	.literal_position
	.align	4
	.global	_start
_start:
	movi	a0, 0
	movi	a2, 3			/* UM = 0, WOE = 0, INTLEVEL = 3 */
	wsr.ps	a2
	rsync
	movi	a1, _estack
	movi	a2, _vector_table
	wsr.vecbase a2
	rsync
	movi	a2, 0
	wsr.intenable a2
	/* zero .bss, the u. areas included (we are not using the stack yet) */
	movi	a2, _sbss
	movi	a3, _ebss
1:	bgeu	a2, a3, 2f
	s32i	a0, a2, 0
	addi	a2, a2, 4
	j	1b
2:	movi	a2, _sbss2		/* SRAM2-section bss and the u. areas */
	movi	a3, _ebss_all
3:	bgeu	a2, a3, 4f
	s32i	a0, a2, 0
	addi	a2, a2, 4
	j	3b
4:	call0	cstart			/* watchdogs off, then main() */
	/*
	 * main() returns in process 1: enter user mode at icode.  Mask
	 * interrupts and set EXCM before writing EPC1, or a tick taken in
	 * between would overwrite EPC1.
	 */
	movi	a2, PS_EXCM | 3
	wsr.ps	a2
	rsync
	movi	a2, UBASE + IRAM_OFFSET
	wsr.epc1 a2
	movi	a1, UBASE + 192 * 1024
	movi	a2, PS_UM | PS_EXCM
	wsr.ps	a2
	rsync
	rfe

/*
 * setjmp(label_t *): save a0, a1, a12-a15.
 */
	.align	4
	.global	setjmp
	.type	setjmp, @function
setjmp:
	s32i	a0, a2, 0
	s32i	a1, a2, 4
	s32i	a12, a2, 8
	s32i	a13, a2, 12
	s32i	a14, a2, 16
	s32i	a15, a2, 20
	movi	a2, 0
	ret

/*
 * longjmp(caddr_t uaddr, label_t *env) / resume(): if uaddr is not the u.
 * area, exchange the contents of u. and u0 first (the kernel stack lives
 * in u., so this code uses no stack).  Returns 1 from the setjmp in env.
 */
	.literal_position
	.align	4
	.global	longjmp
	.global	resume
	.type	longjmp, @function
longjmp:
resume:
	rsil	a4, 3
	movi	a5, u0
	movi	a6, u
	beq	a2, a6, 2f
	l32i	a7, a6, 0		/* u.u_procp */
	s32i	a5, a7, P_ADDR_OFF
	movi	a8, USIZE / 4
	mov	a9, a6
	mov	a10, a5
1:	l32i	a11, a9, 0
	l32i	a12, a10, 0
	s32i	a12, a9, 0
	s32i	a11, a10, 0
	addi	a9, a9, 4
	addi	a10, a10, 4
	addi	a8, a8, -1
	bnez	a8, 1b
	l32i	a7, a6, 0
	s32i	a6, a7, P_ADDR_OFF
2:	l32i	a0, a3, 0
	l32i	a1, a3, 4
	l32i	a12, a3, 8
	l32i	a13, a3, 12
	l32i	a14, a3, 16
	l32i	a15, a3, 20
	rsil	a4, 0
	movi	a2, 1
	ret

/*
 * icode: copied to the start of user RAM and run there (through the I-bus
 * alias) as process 1.  Syscall ABI: number in a8, arguments in a2-a7.
 */
	.section .data.icode, "aw"
	.align	4
	.global	icode
	.global	icodeend
	.global	initflags
icode:
	j	3f
	.align	4
lit_path:
	.word	sbininit - icode + UBASE
lit_argv:
	.word	argv - icode + UBASE
3:	l32r	a2, lit_path
	l32r	a3, lit_argv
	movi	a8, 11			/* SYS_execv */
	syscall
	movi	a8, 1			/* SYS_exit */
	syscall
4:	j	4b
	.align	4
sbininit:
	.ascii	"/sbin/init\0"
initflags:
	.ascii	"-\0\0\0\0\0\0\0\0\0\0"
	.align	4
argv:
	.word	sbininit + 6 - icode + UBASE
	.word	initflags - icode + UBASE
	.word	0
icodeend:
