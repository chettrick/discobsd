/*
 * Time of day across resets for the ESP32-C3, from the RTC timer.
 *
 * The RTC timer (RTC_CNTL_TIME, 48 bits) runs from the RTC slow clock and
 * keeps counting through software and watchdog resets; only a power-on or
 * a CHIP_EN reset clears it.  The RTC_CNTL_STORE registers survive the same
 * resets, so (like ESP-IDF) they hold:
 *	STORE1		slow clock period, microseconds << 19 (calibrated once)
 *	STORE2/3	"boot time": Unix time in microseconds at RTC count 0,
 *			with RTC_MAGIC in the top byte of STORE3
 * At boot the time is boot time + RTC count * period; settimeofday() (date)
 * moves the boot time.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/kernel.h>

#define	REG(a)		(*(volatile u_int *)(a))
#define	RTCC		0x60008000u
#define	TIME_UPDATE	REG(RTCC + 0x0c)
#define	TIME_LOW0	REG(RTCC + 0x10)
#define	TIME_HIGH0	REG(RTCC + 0x14)
#define	STORE1		REG(RTCC + 0x54)
#define	STORE2		REG(RTCC + 0x58)
#define	STORE3		REG(RTCC + 0x5c)
#define	SYST_OP		REG(0x60023004)	/* SYSTIMER unit 0, 16 MHz */
#define	SYST_LO		REG(0x60023044)
#define	RTC_MAGIC	0xb5u

typedef unsigned long long u64;

void rtc_inittodr(void);
void rtc_resettodr(void);

static u64
rtc_count(void)
{
	u_int lo, hi, i;

	TIME_UPDATE = 1u << 31;
	for (i = 0; i < 100; i++)		/* the latch takes a few slow clocks */
		__asm volatile ("nop");
	do {
		hi = TIME_HIGH0 & 0xffff;
		lo = TIME_LOW0;
	} while (hi != (TIME_HIGH0 & 0xffff));
	return (u64)hi << 32 | lo;
}

static u_int
systimer(void)
{
	SYST_OP = 1u << 30;
	while ((SYST_OP & (1u << 29)) == 0)
		;
	return SYST_LO;
}

/* Slow clock period in us << 19, measured against the crystal for 100 ms. */
static u_int
rtc_calibrate(void)
{
	u64 r0, r1;
	u_int t0;

	t0 = systimer();
	r0 = rtc_count();
	while (systimer() - t0 < 1600000)
		;
	r1 = rtc_count();
	if (r1 <= r0)
		return 0;
	return (u_int)(((u64)100000 << 19) / (r1 - r0));
}

static u_int
rtc_period(void)
{
	u_int p = STORE1;

	/* plausible: 2..40 us (25 kHz .. 500 kHz) */
	if (p < (2u << 19) || p > (40u << 19)) {
		p = rtc_calibrate();
		STORE1 = p;
	}
	return p;
}

static u64
rtc_us(void)
{
	u64 t = rtc_count();
	u_int p = rtc_period();

	return (t >> 19) * p + (((t & 0x7ffff) * p) >> 19);
}

void
rtc_inittodr(void)
{
	u64 boot, now;

	if ((STORE3 >> 24) != RTC_MAGIC) {
		printf("rtc: no time kept, using the file system time\n");
		rtc_resettodr();
		return;
	}
	boot = (u64)(STORE3 & 0xffffff) << 32 | STORE2;
	now = boot + rtc_us();
	time.tv_sec = (long)(now / 1000000);
	time.tv_usec = (long)(now % 1000000);
	printf("rtc: time kept across reset (slow clock %u Hz)\n",
	    (u_int)(((u64)1000000 << 19) / rtc_period()));
}

/* The time was set: remember it against the RTC count. */
void
rtc_resettodr(void)
{
	u64 now = (u64)time.tv_sec * 1000000 + time.tv_usec, boot;

	boot = now - rtc_us();
	STORE2 = (u_int)boot;
	STORE3 = (RTC_MAGIC << 24) | ((u_int)(boot >> 32) & 0xffffff);
}
