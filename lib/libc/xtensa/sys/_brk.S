#include "SYS.h"
ENTRY(_brk)
	movi	a8, SYS_sbrk
	syscall
	bnez	a9, 1f
	ret
1:	SYSERR
END(_brk)
