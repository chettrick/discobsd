/*
 * setjmp/longjmp, _setjmp/_longjmp, sigsetjmp/siglongjmp for RV32 ilp32.
 * env[0] = savesigs, env[1] = signal mask, env[2..15] = ra, sp, s0-s11.
 */
	.text
	.align	2
	.globl	setjmp
	.type	setjmp, @function
setjmp:
	li	t0, 1
	sw	t0, 0(a0)
	sw	ra, 8(a0)
	sw	sp, 12(a0)
	sw	s0, 16(a0)
	sw	s1, 20(a0)
	sw	s2, 24(a0)
	sw	s3, 28(a0)
	sw	s4, 32(a0)
	sw	s5, 36(a0)
	sw	s6, 40(a0)
	sw	s7, 44(a0)
	sw	s8, 48(a0)
	sw	s9, 52(a0)
	sw	s10, 56(a0)
	sw	s11, 60(a0)
	mv	s0, a0			/* s0 saved already; reuse it */
	addi	a2, a0, 4		/* oset = &env[1] */
	li	a1, 0			/* set = NULL */
	li	a0, 1			/* SIG_BLOCK */
	call	sigprocmask
	lw	ra, 8(s0)
	lw	s0, 16(s0)
	li	a0, 0
	ret

	.globl	longjmp
	.type	longjmp, @function
longjmp:
	mv	s0, a0
	mv	s1, a1
	li	a2, 0			/* oset = NULL */
	addi	a1, a0, 4		/* set = &env[1] */
	li	a0, 3			/* SIG_SETMASK */
	call	sigprocmask
	mv	a0, s0
	mv	a1, s1
	j	.Lrestore

	.globl	_setjmp
	.type	_setjmp, @function
_setjmp:
	sw	zero, 0(a0)
	sw	ra, 8(a0)
	sw	sp, 12(a0)
	sw	s0, 16(a0)
	sw	s1, 20(a0)
	sw	s2, 24(a0)
	sw	s3, 28(a0)
	sw	s4, 32(a0)
	sw	s5, 36(a0)
	sw	s6, 40(a0)
	sw	s7, 44(a0)
	sw	s8, 48(a0)
	sw	s9, 52(a0)
	sw	s10, 56(a0)
	sw	s11, 60(a0)
	li	a0, 0
	ret

	.globl	_longjmp
	.type	_longjmp, @function
_longjmp:
.Lrestore:
	lw	ra, 8(a0)
	lw	sp, 12(a0)
	lw	s0, 16(a0)
	lw	s1, 20(a0)
	lw	s2, 24(a0)
	lw	s3, 28(a0)
	lw	s4, 32(a0)
	lw	s5, 36(a0)
	lw	s6, 40(a0)
	lw	s7, 44(a0)
	lw	s8, 48(a0)
	lw	s9, 52(a0)
	lw	s10, 56(a0)
	lw	s11, 60(a0)
	mv	a0, a1
	bnez	a0, 1f
	li	a0, 1
1:	ret

	.globl	sigsetjmp
	.type	sigsetjmp, @function
sigsetjmp:
	bnez	a1, setjmp
	j	_setjmp

	.globl	siglongjmp
	.type	siglongjmp, @function
siglongjmp:
	lw	t0, 0(a0)
	bnez	t0, longjmp
	j	_longjmp
