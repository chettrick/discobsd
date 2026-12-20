#include "SYS.h"
ENTRY(sigaction)
	movi	a5, sigtramp		/* arg4: address of sigtramp */
	movi	a8, SYS_sigaction
	syscall
	bnez	a9, 1f
	ret
1:	SYSERR
END(sigaction)

/* Signal handlers return here with sp at the kernel's sigframe. */
ENTRY(sigtramp)
	movi	a8, SYS_sigreturn
	syscall
	movi	a8, SYS_exit
	syscall
END(sigtramp)
