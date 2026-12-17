#include "SYS.h"
ENTRY(_exit)
	li	a7, SYS_exit
	ecall
1:	j	1b
END(_exit)
