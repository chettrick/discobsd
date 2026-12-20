/*
 * Interrupt priority levels for the ESP32-S3 (Xtensa LX7, call0 kernel).
 * All device interrupts used by the kernel are level 1; an spl that blocks
 * anything raises PS.INTLEVEL to 3, spl0 lowers it to 0.
 */
#ifndef	_MACHINE_INTR_H_
#define	_MACHINE_INTR_H_

#define	PS_INTLEVEL_MASK 0x0000000f
#define	PS_EXCM		0x00000010
#define	PS_UM		0x00000020
#define	PS_WOE		0x00040000

#ifdef	KERNEL
#ifndef __ASSEMBLER__

static inline int
xt_rsil(int level)
{
	int old;
	switch (level) {
	case 0:  __asm volatile ("rsil %0, 0" : "=a"(old) :: "memory"); break;
	case 1:  __asm volatile ("rsil %0, 1" : "=a"(old) :: "memory"); break;
	default: __asm volatile ("rsil %0, 3" : "=a"(old) :: "memory"); break;
	}
	return old;
}

static inline void
splx(int s)
{
	__asm volatile ("wsr.ps %0; rsync" :: "a"(s) : "memory");
}

#define	splhigh()	xt_rsil(3)
#define	splclock()	xt_rsil(3)
#define	spltty()	xt_rsil(3)
#define	splnet()	xt_rsil(3)
#define	splbio()	xt_rsil(3)
#define	splsoftclock()	xt_rsil(0)
#define	spl0()		xt_rsil(0)

#endif	/* !__ASSEMBLER__ */
#endif	/* KERNEL */
#endif	/* !_MACHINE_INTR_H_ */
