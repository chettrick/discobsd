#include "SYS.h"
ENTRY(pipe)
	mv	t2, a0			/* &filedes[0] */
	li	a7, SYS_pipe
	ecall
	bnez	t0, 1f
	sw	a0, 0(t2)
	sw	a1, 4(t2)
	li	a0, 0
	ret
1:	SYSERR
END(pipe)
