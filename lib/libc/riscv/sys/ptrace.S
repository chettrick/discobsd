#include "SYS.h"
ENTRY(ptrace)
	la	t1, errno
	sw	zero, 0(t1)
	li	a7, SYS_ptrace
	ecall
	bnez	t0, 1f
	ret
1:	SYSERR
END(ptrace)
