/*
 * setjmp/longjmp, _setjmp/_longjmp, sigsetjmp/siglongjmp for Xtensa call0.
 * env[0] = savesigs, env[1] = signal mask, env[2..7] = a0, a1, a12-a15.
 */
	.text
	.align	4
	.globl	setjmp
	.type	setjmp, @function
setjmp:
	movi	a3, 1
	s32i	a3, a2, 0
	s32i	a0, a2, 8
	s32i	a1, a2, 12
	s32i	a12, a2, 16
	s32i	a13, a2, 20
	s32i	a14, a2, 24
	s32i	a15, a2, 28
	mov	a12, a2			/* a12 saved already; reuse it */
	addi	a4, a2, 4		/* oset = &env[1] */
	movi	a3, 0			/* set = NULL */
	movi	a2, 1			/* SIG_BLOCK */
	call0	sigprocmask
	l32i	a0, a12, 8
	l32i	a12, a12, 16
	movi	a2, 0
	ret

	.align	4
	.globl	longjmp
	.type	longjmp, @function
longjmp:
	mov	a12, a2
	mov	a13, a3
	movi	a4, 0			/* oset = NULL */
	addi	a3, a2, 4		/* set = &env[1] */
	movi	a2, 3			/* SIG_SETMASK */
	call0	sigprocmask
	mov	a2, a12
	mov	a3, a13
	j	.Lrestore

	.align	4
	.globl	_setjmp
	.type	_setjmp, @function
_setjmp:
	movi	a3, 0
	s32i	a3, a2, 0
	s32i	a0, a2, 8
	s32i	a1, a2, 12
	s32i	a12, a2, 16
	s32i	a13, a2, 20
	s32i	a14, a2, 24
	s32i	a15, a2, 28
	movi	a2, 0
	ret

	.align	4
	.globl	_longjmp
	.type	_longjmp, @function
_longjmp:
.Lrestore:
	l32i	a0, a2, 8
	l32i	a1, a2, 12
	l32i	a12, a2, 16
	l32i	a13, a2, 20
	l32i	a14, a2, 24
	l32i	a15, a2, 28
	mov	a2, a3
	bnez	a2, 1f
	movi	a2, 1
1:	ret

	.align	4
	.globl	sigsetjmp
	.type	sigsetjmp, @function
sigsetjmp:
	bnez	a3, setjmp
	j	_setjmp

	.align	4
	.globl	siglongjmp
	.type	siglongjmp, @function
siglongjmp:
	l32i	a4, a2, 0
	bnez	a4, longjmp
	j	_longjmp
