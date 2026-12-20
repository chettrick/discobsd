/*
 * ESP32-C3 interrupt levels.  There is one level in use: mstatus.MIE on
 * or off (the interrupt-matrix threshold is left at its lowest value).
 */
#ifndef	_MACHINE_INTR_H_
#define	_MACHINE_INTR_H_

#define	MSTATUS_MIE	0x00000008
#define	MSTATUS_MPIE	0x00000080
#define	MSTATUS_MPP	0x00001800	/* 0 = U, 3 = M */
#define	MSTATUS_MPRV	0x00020000

#ifdef	KERNEL
#ifndef __ASSEMBLER__
static inline int
rv_splhigh(void)
{
	int old;
	__asm volatile ("csrrci %0, mstatus, 8" : "=r"(old) :: "memory");
	return old & MSTATUS_MIE;
}

static inline int
rv_spl0(void)
{
	int old;
	__asm volatile ("csrrsi %0, mstatus, 8" : "=r"(old) :: "memory");
	return old & MSTATUS_MIE;
}

static inline void
splx(int s)
{
	if (s & MSTATUS_MIE)
		__asm volatile ("csrsi mstatus, 8" ::: "memory");
	else
		__asm volatile ("csrci mstatus, 8" ::: "memory");
}

#define	splhigh()	rv_splhigh()
#define	splclock()	rv_splhigh()
#define	spltty()	rv_splhigh()
#define	splnet()	rv_splhigh()
#define	splbio()	rv_splhigh()
#define	splsoftclock()	rv_spl0()
#define	spl0()		rv_spl0()
#endif	/* !__ASSEMBLER__ */
#endif	/* KERNEL */

#endif	/* !_MACHINE_INTR_H_ */
