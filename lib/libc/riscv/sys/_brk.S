#include "SYS.h"
ENTRY(_brk)
	li	a7, SYS_sbrk
	ecall
	bnez	t0, 1f
	ret
1:	SYSERR
END(_brk)
