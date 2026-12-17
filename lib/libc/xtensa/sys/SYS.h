/*
 * System call stubs for the ESP32-S3 (Xtensa, call0 ABI).
 * Number in a8, arguments in a2-a7; on return a9 != 0 means error with
 * the errno value in a2.
 */
#include <syscall.h>

#define	ENTRY(x) \
	.text; \
	.align	4; \
	.globl	x; \
	.type	x, @function; \
x:

#define	END(x) \
	.size	x, . - x

#define	SYSERR \
	movi	a10, errno; \
	s32i	a2, a10, 0; \
	movi	a2, -1; \
	ret

#define	SYS(x) \
	ENTRY(x); \
	movi	a8, SYS_##x; \
	syscall; \
	bnez	a9, 1f; \
	ret; \
1:	SYSERR; \
	END(x)
