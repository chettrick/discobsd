#include "SYS.h"
ENTRY(_exit)
	movi	a8, SYS_exit
	syscall
1:	j	1b
END(_exit)
