/*
 * System call stubs for the ESP32-C3 (RV32, ilp32).
 * Number in a7, arguments in a0-a5; on return t0 != 0 means error with
 * the errno value in a0.
 */
#include <syscall.h>

#define	ENTRY(x) \
	.text; \
	.align	2; \
	.globl	x; \
	.type	x, @function; \
x:

#define	END(x) \
	.size	x, . - x

#define	SYSERR \
	la	t1, errno; \
	sw	a0, 0(t1); \
	li	a0, -1; \
	ret

#define	SYS(x) \
	ENTRY(x); \
	li	a7, SYS_##x; \
	ecall; \
	bnez	t0, 1f; \
	ret; \
1:	SYSERR; \
	END(x)
