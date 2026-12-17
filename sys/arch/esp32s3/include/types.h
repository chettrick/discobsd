#ifndef	_XTENSA_TYPES_H_
#define	_XTENSA_TYPES_H_
/* Kernel context for setjmp/longjmp/resume: a0, a1, a12-a15, ps. */
typedef	struct label_t {
	long val[8];
} label_t;
#endif	/* !_XTENSA_TYPES_H_ */
