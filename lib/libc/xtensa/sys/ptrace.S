#include "SYS.h"
ENTRY(ptrace)
	movi	a10, errno
	movi	a11, 0
	s32i	a11, a10, 0
	movi	a8, SYS_ptrace
	syscall
	bnez	a9, 1f
	ret
1:	SYSERR
END(ptrace)
