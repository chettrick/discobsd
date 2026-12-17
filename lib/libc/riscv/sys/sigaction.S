#include "SYS.h"
ENTRY(sigaction)
	la	a3, sigtramp		/* arg4: address of sigtramp */
	li	a7, SYS_sigaction
	ecall
	bnez	t0, 1f
	ret
1:	SYSERR
END(sigaction)

/* Signal handlers return here with sp at the kernel's sigframe. */
ENTRY(sigtramp)
	li	a7, SYS_sigreturn
	ecall
	li	a7, SYS_exit
	ecall
END(sigtramp)
