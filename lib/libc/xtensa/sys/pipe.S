#include "SYS.h"
ENTRY(pipe)
	mov	a11, a2			/* &filedes[0] */
	movi	a8, SYS_pipe
	syscall
	bnez	a9, 1f
	s32i	a2, a11, 0
	s32i	a3, a11, 4
	movi	a2, 0
	ret
1:	SYSERR
END(pipe)
