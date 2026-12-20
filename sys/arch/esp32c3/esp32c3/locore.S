/*
 * ESP32-C3 (RV32IMC) low-level code for the 2.11BSD kernel.  The kernel
 * runs in M-mode, user processes in U-mode.  mscratch holds the kernel
 * stack top while user code runs and 0 while the kernel runs, so the
 * trap entry can tell where it came from.
 */
#include <machine/intr.h>

#define	USIZE		3072
#define	P_ADDR_OFF	60		/* offsetof(struct proc, p_addr), checked in machdep.c */
#define	UBASE		0x3FCA4000	/* USER_DATA_START (D-bus) */
#define	USIZE_USER	0x34000		/* USER_DATA_SIZE */
#define	IRAM_OFFSET	0x00700000
#define	TF_PC		128
#define	TF_STATUS	132
#define	TF_CAUSE	136
#define	TF_TVAL		140
#define	TFSZ		144

#define	SAVE(r, n)	sw x##r, (4 * n)(sp)
#define	LOAD(r, n)	lw x##r, (4 * n)(sp)

	.option	norvc
	.option	norelax

/*
 * Vector table: mtvec is vectored on the ESP32-C3; slot 0 = exceptions,
 * slots 1-31 = CPU interrupts.  All go to the same entry (mcause tells).
 */
	.section .vectors, "ax"
	.align	8
	.global	_vector_table
_vector_table:
	.rept	32
	j	trap_entry
	.endr

	.text
	.align	2
trap_entry:
	csrrw	sp, mscratch, sp
	bnez	sp, from_user
	csrrw	sp, mscratch, sp	/* from the kernel: put sp back, mscratch = 0 */
	addi	sp, sp, -TFSZ
	SAVE(1, 1)
	SAVE(5, 5)
	addi	x5, sp, TFSZ
	SAVE(5, 2)			/* sp before the trap */
	j	save_rest
from_user:				/* sp = kernel stack top, mscratch = user sp */
	addi	sp, sp, -TFSZ
	SAVE(1, 1)
	SAVE(5, 5)
	csrr	x5, mscratch
	SAVE(5, 2)
	csrw	mscratch, zero
save_rest:
	SAVE(3, 3)
	SAVE(4, 4)
	SAVE(6, 6)
	SAVE(7, 7)
	SAVE(8, 8)
	SAVE(9, 9)
	SAVE(10, 10)
	SAVE(11, 11)
	SAVE(12, 12)
	SAVE(13, 13)
	SAVE(14, 14)
	SAVE(15, 15)
	SAVE(16, 16)
	SAVE(17, 17)
	SAVE(18, 18)
	SAVE(19, 19)
	SAVE(20, 20)
	SAVE(21, 21)
	SAVE(22, 22)
	SAVE(23, 23)
	SAVE(24, 24)
	SAVE(25, 25)
	SAVE(26, 26)
	SAVE(27, 27)
	SAVE(28, 28)
	SAVE(29, 29)
	SAVE(30, 30)
	SAVE(31, 31)
	csrr	t0, mepc
	sw	t0, TF_PC(sp)
	csrr	t0, mstatus
	sw	t0, TF_STATUS(sp)
	csrr	t0, mcause
	sw	t0, TF_CAUSE(sp)
	csrr	t0, mtval
	sw	t0, TF_TVAL(sp)
	mv	a0, sp
	call	trap
	/* return from the trap, interrupts off */
	csrci	mstatus, MSTATUS_MIE
	lw	t0, TF_PC(sp)
	csrw	mepc, t0
	lw	t0, TF_STATUS(sp)
	csrw	mstatus, t0
	li	t1, MSTATUS_MPP
	and	t0, t0, t1
	bnez	t0, 1f
	la	t0, _estack		/* back to U-mode: next trap uses the kernel stack */
	csrw	mscratch, t0
1:	LOAD(1, 1)
	LOAD(3, 3)
	LOAD(4, 4)
	LOAD(5, 5)
	LOAD(6, 6)
	LOAD(7, 7)
	LOAD(8, 8)
	LOAD(9, 9)
	LOAD(10, 10)
	LOAD(11, 11)
	LOAD(12, 12)
	LOAD(13, 13)
	LOAD(14, 14)
	LOAD(15, 15)
	LOAD(16, 16)
	LOAD(17, 17)
	LOAD(18, 18)
	LOAD(19, 19)
	LOAD(20, 20)
	LOAD(21, 21)
	LOAD(22, 22)
	LOAD(23, 23)
	LOAD(24, 24)
	LOAD(25, 25)
	LOAD(26, 26)
	LOAD(27, 27)
	LOAD(28, 28)
	LOAD(29, 29)
	LOAD(30, 30)
	LOAD(31, 31)
	LOAD(2, 2)
	mret

/*
 * Kernel entry from the ESP-IDF 2nd-stage bootloader.
 */
	.section .text.start, "ax"
	.global	_start
_start:
	csrci	mstatus, MSTATUS_MIE
	la	sp, _estack
	la	t0, _vector_table
	ori	t0, t0, 1		/* vectored mode */
	csrw	mtvec, t0
	csrw	mscratch, zero
	/* zero .bss and the u. areas (no stack use yet) */
	la	t0, _sbss
	la	t1, _ebss
1:	bgeu	t0, t1, 2f
	sw	zero, 0(t0)
	addi	t0, t0, 4
	j	1b
2:	la	t0, _sbss2
	la	t1, _ebss_all
3:	bgeu	t0, t1, 4f
	sw	zero, 0(t0)
	addi	t0, t0, 4
	j	3b
4:	call	cstart			/* watchdogs off, then main() */
	/*
	 * main() returns in process 1: enter U-mode at icode (I-bus alias of
	 * the start of user RAM), interrupts on there.
	 */
	csrci	mstatus, MSTATUS_MIE
	call	user_pmp_init
	li	t0, UBASE + IRAM_OFFSET
	csrw	mepc, t0
	li	t0, MSTATUS_MPP
	csrc	mstatus, t0		/* MPP = U */
	li	t0, MSTATUS_MPIE
	csrs	mstatus, t0
	la	t0, _estack
	csrw	mscratch, t0
	li	sp, UBASE + USIZE_USER
	mret

/*
 * setjmp(label_t *): save ra, sp, s0-s11.
 */
	.text
	.global	setjmp
	.type	setjmp, @function
setjmp:
	sw	ra, 0(a0)
	sw	sp, 4(a0)
	sw	s0, 8(a0)
	sw	s1, 12(a0)
	sw	s2, 16(a0)
	sw	s3, 20(a0)
	sw	s4, 24(a0)
	sw	s5, 28(a0)
	sw	s6, 32(a0)
	sw	s7, 36(a0)
	sw	s8, 40(a0)
	sw	s9, 44(a0)
	sw	s10, 48(a0)
	sw	s11, 52(a0)
	li	a0, 0
	ret

/*
 * longjmp(caddr_t uaddr, label_t *env) / resume(): if uaddr is not the u.
 * area, exchange the contents of u. and u0 first (the kernel stack lives
 * in u., so this code uses no stack).  Returns 1 from the setjmp in env.
 */
	.global	longjmp
	.global	resume
	.type	longjmp, @function
longjmp:
resume:
	csrci	mstatus, MSTATUS_MIE
	la	t0, u0
	la	t1, u
	beq	a0, t1, 2f
	lw	t2, 0(t1)		/* u.u_procp */
	sw	t0, P_ADDR_OFF(t2)
	li	t3, USIZE / 4
	mv	t4, t1
	mv	t5, t0
1:	lw	t6, 0(t4)
	lw	a2, 0(t5)
	sw	a2, 0(t4)
	sw	t6, 0(t5)
	addi	t4, t4, 4
	addi	t5, t5, 4
	addi	t3, t3, -1
	bnez	t3, 1b
	lw	t2, 0(t1)
	sw	t1, P_ADDR_OFF(t2)
2:	lw	ra, 0(a1)
	lw	sp, 4(a1)
	lw	s0, 8(a1)
	lw	s1, 12(a1)
	lw	s2, 16(a1)
	lw	s3, 20(a1)
	lw	s4, 24(a1)
	lw	s5, 28(a1)
	lw	s6, 32(a1)
	lw	s7, 36(a1)
	lw	s8, 40(a1)
	lw	s9, 44(a1)
	lw	s10, 48(a1)
	lw	s11, 52(a1)
	csrsi	mstatus, MSTATUS_MIE
	li	a0, 1
	ret

/*
 * icode: copied to the start of user RAM and run there (through the I-bus
 * alias) as process 1.  Syscall ABI: number in a7, arguments in a0-a5.
 * Pointers handed to the kernel are D-bus addresses.
 */
	.section .data.icode, "aw"
	.align	2
	.global	icode
	.global	icodeend
	.global	initflags
icode:					/* fixed layout: strings at +64/+80, argv at +96 */
	li	a0, UBASE + 64
	li	a1, UBASE + 96
	li	a7, 11			/* SYS_execv */
	ecall
	li	a7, 1			/* SYS_exit */
	ecall
4:	j	4b
	.org	icode + 64
sbininit:
	.ascii	"/sbin/init\0"
	.org	icode + 80
initflags:
	.ascii	"-\0\0\0\0\0\0\0\0\0\0"
	.org	icode + 96
argv:
	.word	UBASE + 64 + 6
	.word	UBASE + 80
	.word	0
icodeend:
