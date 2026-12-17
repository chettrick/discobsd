#ifndef	_RISCV_TYPES_H_
#define	_RISCV_TYPES_H_
/* Kernel context for setjmp/longjmp/resume: ra, sp, s0-s11. */
typedef	struct label_t {
	long val[16];
} label_t;
#endif	/* !_RISCV_TYPES_H_ */
