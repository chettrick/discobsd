/*
 * Copyright (c) 1986 Regents of the University of California.
 * All rights reserved.  The Berkeley software License Agreement
 * specifies the terms and conditions for redistribution.
 *
 *	@(#)cpu.h	1.5 (2.11BSD GTE) 1998/4/3
 */

/*
 * CTL_MACHDEP definitions.
 */
#define	CPU_CONSDEV		1	/* dev_t: console terminal device */
#define	CPU_ERRMSG		2	/* get error message by errno */
#define	CPU_NLIST		3	/* get name address */
#define	CPU_FREQ_KHZ		4	/* processor clock in kHz */
#define	CPU_BUS_KHZ		5	/* i/o bus clock in kHz */
#define	CPU_MPU			6	/* node: memory protection unit */
#define	CPU_FLASH		7	/* node: SPI flash statistics and read mode */
#define	CPU_MAXID		8	/* number of valid machdep ids */

#define	FLASH_STATS		1	/* struct flstat; writing anything clears it */
#define	FLASH_FAST		2	/* int: 1 = FAST_READ at 40 MHz */
#define	FLASH_TEST		3	/* int: read-compare 64 KB slow vs fast, returns bad bytes */
#define	FLASH_PREERASE		4	/* int: 1 = erase free swap sectors ahead while idle */

#ifndef	KERNEL
#define	CTL_MACHDEP_NAMES { \
	{ 0, 0 }, \
	{ "console_device", CTLTYPE_STRUCT }, \
	{ 0, 0 }, \
	{ 0, 0 }, \
	{ "cpu_khz", CTLTYPE_INT }, \
	{ "bus_khz", CTLTYPE_INT }, \
	{ "mpu", CTLTYPE_NODE }, \
	{ "flash", CTLTYPE_NODE }, \
}
#endif	/* !KERNEL */
