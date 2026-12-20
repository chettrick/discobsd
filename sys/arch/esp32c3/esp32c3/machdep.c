/*
 * Machine-dependent code for the ESP32-C3 (ESP32-C3-MINI-1): start-up,
 * configuration, delays, reset, and the small library routines the kernel
 * expects from the platform.  Derived from the DiscoBSD STM32 port.
 */
#include <sys/param.h>
#include <sys/dir.h>
#include <sys/inode.h>
#include <sys/user.h>
#include <sys/proc.h>
#include <sys/fs.h>
#include <sys/map.h>
#include <sys/buf.h>
#include <sys/file.h>
#include <sys/clist.h>
#include <sys/callout.h>
#include <sys/reboot.h>
int fl_idle(void);
#include <sys/msgbuf.h>
#include <sys/namei.h>
#include <sys/mount.h>
#include <sys/systm.h>
#include <sys/config.h>
#include <sys/tty.h>
#define offsetof(t, m) __builtin_offsetof(t, m)

_Static_assert(offsetof(struct proc, p_addr) == 60, "P_ADDR_OFF in locore.S");
_Static_assert(sizeof(struct user) <= USIZE, "u. area too big");

char	machine[] = MACHINE;
char	machine_arch[] = MACHINE_ARCH;
char	cpu_model[64];
int	hz = HZ;
int	usechz = (1000000L + HZ - 1) / HZ;

#ifdef TIMEZONE
struct timezone		tz = { TIMEZONE, DST };
#else
struct timezone		tz = { 8 * 60, 1 };
#endif

int			nproc = NPROC;

struct namecache	namecache[NNAMECACHE];
char			bufdata[NBUF * MAXBSIZE];
struct inode		inode[NINODE];
struct callout		callout[NCALL];
struct mount		mount[NMOUNT];
struct buf		buf[NBUF], bfreelist[BQUEUES];
struct bufhd		bufhash[BUFHSZ];
struct cblock		cfree[NCLIST];
struct proc		proc[NPROC];
struct file		file[NFILE];

/*
 * Remove the ifdef/endif to run the kernel in unsecure mode even when in
 * a multiuser state.  Normally 'init' raises the security level to 1
 * upon transitioning to multiuser.  Setting the securelevel to -1 prevents
 * the secure level from being raised by init.
 */
#ifdef PERMANENTLY_INSECURE
int	securelevel = -1;
#else
int	securelevel = 0;
#endif

struct mapent	swapent[SMAPSIZ];
struct map	swapmap[1] = {
	{ swapent,
	  &swapent[SMAPSIZ],
	  "swapmap" },
};

int	waittime = -1;

static int
nodump(dev_t dev)
{
	printf("\ndumping to dev %o off %D: not implemented\n",
	    dumpdev, dumplo);

	return 0;
}

int (*dump)(dev_t) = nodump;

dev_t	pipedev;
daddr_t	dumplo = (daddr_t)1024;


#ifndef CPU_KHZ
#define CPU_KHZ	40000		/* ROM leaves the core on the 40 MHz crystal */
#endif
u_int	ccount_per_tick = CPU_KHZ * 1000 / HZ;

void	uart_init(void);
void	uart_putc_raw(int c);
void	spiflash_init(void);

/* ESP32-C3 has no mcycle: machine performance counter (mpcer 0x7E0, mpcmr 0x7E1, mpccr 0x7E2). */
static inline u_int rdcycle(void) { u_int v; __asm volatile ("csrr %0, 0x7e2" : "=r"(v)); return v; }

#define	REG(a)	(*(volatile u_int *)(a))
static void
watchdogs_off(void)
{
	/* ESP32-C3 offsets: rtc_cntl_reg.h, timer_group_reg.h */
	REG(0x600080a8) = 0x50d83aa1; REG(0x60008090) = 0; REG(0x600080a8) = 0;	/* RTC WDT */
	REG(0x6001f064) = 0x50d83aa1; REG(0x6001f048) = 0; REG(0x6001f064) = 0;	/* TIMG0 WDT */
	REG(0x60020064) = 0x50d83aa1; REG(0x60020048) = 0; REG(0x60020064) = 0;	/* TIMG1 WDT */
	REG(0x600080b0) = 0x8f1d312a; REG(0x600080ac) |= 1u << 30; REG(0x600080b0) = 0; /* super WDT */
}

int main(void);
u_int cpu_mhz = 160;

/*
 * PMP for U-mode: execute on the I-bus alias of user RAM, read/write on
 * its D-bus range, nothing else (no entry matches = no access for U).
 */
void
user_pmp_init(void)
{
	u_int ib = (u_int)__user_data_start + IRAM_OFFSET, ie = (u_int)__user_data_end + IRAM_OFFSET;
	u_int db = (u_int)__user_data_start, de = (u_int)__user_data_end;
	u_int cfg = (0x0Du << 8) | (0x0Bu << 24);	/* entry 1: TOR R X, entry 3: TOR R W */

	__asm volatile ("csrw pmpaddr0, %0" :: "r"(ib >> 2));
	__asm volatile ("csrw pmpaddr1, %0" :: "r"(ie >> 2));
	__asm volatile ("csrw pmpaddr2, %0" :: "r"(db >> 2));
	__asm volatile ("csrw pmpaddr3, %0" :: "r"(de >> 2));
	__asm volatile ("csrw pmpcfg0, %0" :: "r"(cfg));
	/* entry 4: NAPOT 256 B over the vector table, X only.  The C3 fetches
	 * the vector slot of an interrupt taken in U-mode under U permissions. */
	{ extern char _vector_table[];
	  u_int v = ((u_int)_vector_table >> 2) | 0x1f;
	  __asm volatile ("csrw pmpaddr4, %0" :: "r"(v));
	  __asm volatile ("csrw pmpcfg1, %0" :: "r"(0x1Cu)); }
}

/*
 * User code is loaded through the data bus.  On the chip SRAM1 is one
 * memory seen by both buses, so this copy writes each word onto itself;
 * Espressif's QEMU models IRAM and DRAM as separate memories, so there it
 * moves the code to where instruction fetches see it.  Word accesses only
 * (the instruction bus does not take byte stores).
 */
void
user_text_sync(u_int daddr, u_int len)
{
	volatile u_int *s = (u_int *)(daddr & ~3u);
	volatile u_int *d = (u_int *)((daddr & ~3u) + IRAM_OFFSET);
	u_int n = (len + (daddr & 3) + 3) / 4;

	while (n--)
		*d++ = *s++;
}


/*
 * CPU 160 MHz from the 40 MHz crystal (ESP-IDF rtc_clk.c for esp32c3):
 * BBPLL 480 MHz, CPU = PLL/3, APB 80 MHz.  The ROM leaves the CPU on
 * XTAL/2 when it boots us directly.  Analog registers go through the ROM's
 * regi2c helpers (esp_hal_regi2c/esp32c3/rom.regi2c.ld).
 */
#define R32(a)		(*(volatile u_int *)(a))
#define ROM_I2C_W	((void (*)(int, int, int, int))0x4000195c)
#define ROM_I2C_WM	((void (*)(int, int, int, int, int, int))0x40001960)
#define BBPLL		0x66
static void
clock_160mhz(void)
{
	u_int t, sclk;

	while (((R32(0x6000001C) >> 16) & 0x3ff) != 0)	/* UART0 tx fifo empty */
		;
	for (t = 0; t < 20000; t++)		/* last character out */
		__asm volatile ("nop");
	R32(0x6000E044) &= ~(1u << 17);		/* ANA_CONFIG: BBPLL i2c on */
	R32(0x60008000) &= ~((1u << 6) | (1u << 8) | (1u << 10));	/* power up BBPLL */
	R32(0x600C0008) |= 1u << 2;		/* PLL_FREQ_SEL = 480 MHz */
	R32(0x6000E040) &= ~(1u << 2);		/* calibration start */
	R32(0x6000E040) |= 1u << 3;
	ROM_I2C_W(BBPLL, 0, 4, 0x6B);		/* MODE_HF */
	ROM_I2C_W(BBPLL, 0, 2, (5 << 4) | 0);	/* dchgp 5, div_ref 0 */
	ROM_I2C_W(BBPLL, 0, 3, 8);		/* div7_0 */
	ROM_I2C_WM(BBPLL, 0, 5, 2, 0, 0);	/* dr1 */
	ROM_I2C_WM(BBPLL, 0, 5, 6, 4, 0);	/* dr3 */
	ROM_I2C_W(BBPLL, 0, 6, (2 << 6) | (1 << 4) | 3);	/* dcur */
	ROM_I2C_WM(BBPLL, 0, 9, 1, 0, 2);	/* vco dbias */
	ROM_I2C_WM(BBPLL, 0, 6, 5, 4, 2);	/* dhref */
	ROM_I2C_WM(BBPLL, 0, 6, 7, 6, 1);	/* dlref */
	for (t = 0; t < 20000; t++)		/* >= 1 ms at 20 MHz: PLL lock */
		__asm volatile ("nop");
	R32(0x600C0008) = (R32(0x600C0008) & ~3u) | 1;		/* CPUPERIOD_SEL 160 */
	R32(0x600C0058) = (R32(0x600C0058) & ~((3u << 10) | 0x3ffu)) | (1u << 10);	/* PLL, div 1 */
	sclk = (R32(0x60000078) >> 20) & 3;	/* UART0 sclk: 1 APB, 3 XTAL */
	if (sclk == 1) {
		u_int div16 = (80000000u * 16 + 57600) / 115200;
		R32(0x60000078) &= ~0xffu;	/* sclk_div_num 0 */
		R32(0x60000014) = ((div16 & 15) << 20) | (div16 >> 4);
	}
}

/* Called from _start with .bss zeroed and interrupts masked. */
void
cstart(void)
{
	watchdogs_off();
	clock_160mhz();
	uart_init();
	main();
}

void
startup(void)
{
	u_int now;

	physmem = 384 * 1024;
	/*
	 * Tick: SYSTIMER target 0 in period mode (16 MHz counter, crystal
	 * based), routed through the interrupt matrix to CPU interrupt 1.
	 */
	REG(0x600c0010) |= 1u << 29;		/* SYSTEM_PERIP_CLK_EN0: systimer */
	REG(0x600c0018) &= ~(1u << 29);		/* out of reset */
	REG(0x60023000) |= (1u << 31) | (1u << 30);	/* CONF: clk_en, unit0 work_en */
	REG(0x60023034) = (1u << 30) | (16000000 / HZ);	/* TARGET0_CONF: period mode, unit 0 */
	REG(0x60023050) = 1;			/* COMP0_LOAD */
	REG(0x60023000) |= 1u << 24;		/* target0 work_en */
	REG(0x6002306c) = 1;			/* INT_CLR */
	REG(0x60023064) |= 1;			/* INT_ENA target 0 */
	REG(0x600c2094) = 1;			/* SYSTIMER_TARGET0_INT_MAP -> CPU int 1 */
	REG(0x600c2108) &= ~(1u << 1);		/* level type */
	REG(0x600c2118) = 1;			/* CPU_INT_PRI_1 = 1 */
	REG(0x600c2194) = 1;			/* threshold 1: priority 1 passes */
	REG(0x600c2104) |= 1u << 1;		/* CPU_INT_ENABLE */
	(void)now;
#ifdef SINGLEUSER
	boothowto = RB_SINGLE;
#else
	boothowto = 0;
#endif
}

static void
cpuidentify(void)
{
	u_int c0, c1, t0;

	__asm volatile ("csrw 0x7e0, %0; csrw 0x7e1, %1" :: "r"(1), "r"(1));	/* count cycles */
	t0 = REG(0x60023044);			/* rough clock: cycles over 1 ms of systimer */
	c0 = rdcycle();
	REG(0x60023004) = 1u << 30;		/* UNIT0_OP: update */
	while ((REG(0x60023004) & (1u << 29)) == 0)
		;
	t0 = REG(0x60023044);
	do {
		REG(0x60023004) = 1u << 30;
		while ((REG(0x60023004) & (1u << 29)) == 0)
			;
	} while (REG(0x60023044) - t0 < 16000);
	c1 = rdcycle();
	cpu_mhz = (c1 - c0 + 500) / 1000;
	bcopy("ESP32-C3 (RISC-V RV32IMC)", cpu_model, 26);
	printf("cpu: %s, %u MHz, kernel in SRAM, M/U modes, PMP\n", cpu_model, cpu_mhz);
	printf("oscillator: 40 MHz crystal; tick from SYSTIMER at %u Hz\n", HZ);
}

static int
is_controller_alive(struct driver *driver, int unit)
{
	struct conf_ctlr *ctlr;

	if (driver == 0)
		return 1;
	for (ctlr = conf_ctlr_init; ctlr->ctlr_driver; ctlr++)
		if (ctlr->ctlr_driver == driver && ctlr->ctlr_unit == unit && ctlr->ctlr_alive)
			return 1;
	return 0;
}

void
config(void)
{
	struct conf_ctlr *ctlr;
	struct conf_device *dev;

	cpuidentify();
	for (ctlr = conf_ctlr_init; ctlr->ctlr_driver; ctlr++)
		if ((*ctlr->ctlr_driver->d_init)(ctlr))
			ctlr->ctlr_alive = 1;
	for (dev = conf_device_init; dev->dev_driver; dev++)
		if (is_controller_alive(dev->dev_cdriver, dev->dev_ctlr))
			if ((*dev->dev_driver->d_init)(dev))
				dev->dev_alive = 1;
}

void
idle(void)
{
	noproc = 1;
	int x = spl0();
	if (!fl_idle())			/* erase-ahead of free swap sectors */
		__asm volatile ("wfi");
	splx(x);
}

static void
cpu_reset(void)
{
	/* RTC_CNTL_OPTIONS0: SW_SYS_RST */
	REG(0x60008000) |= 1u << 31;
	for (;;)
		;
}

void
boot(dev_t dev, int howto)
{
	if ((howto & RB_NOSYNC) == 0 && waittime < 0 && bfreelist[0].b_forw) {
		struct fs *fp;
		struct buf *bp;
		int iter, nbusy;

		fp = getfs(rootdev);
		if (fp)
			fp->fs_fmod = 1;
		waittime = 0;
		printf("syncing disks... ");
		(void)splnet();
		sync();
		for (iter = 0; iter < 20; iter++) {
			nbusy = 0;
			for (bp = &buf[NBUF]; --bp >= buf;)
				if (bp->b_flags & B_BUSY)
					nbusy++;
			if (nbusy == 0)
				break;
			printf("%d ", nbusy);
			mdelay(40L * iter);
		}
		printf("done\n");
	}
	(void)splhigh();
	if (!(howto & RB_HALT)) {
		if ((howto & RB_DUMP) && dumpdev != NODEV)
			(*dump)(dumpdev);
		cpu_reset();
	}
	printf("halted\n");
	for (;;)
		__asm volatile ("wfi");
}

void
mdelay(u_int msec)
{
	u_int start, n = msec * 16000;		/* SYSTIMER unit 0 at 16 MHz */

	REG(0x60023004) = 1u << 30;
	while ((REG(0x60023004) & (1u << 29)) == 0)
		;
	start = REG(0x60023044);
	for (;;) {
		REG(0x60023004) = 1u << 30;
		while ((REG(0x60023004) & (1u << 29)) == 0)
			;
		if (REG(0x60023044) - start >= n)
			break;
	}
}

void
led_control(int mask, int on)
{
	(void)mask; (void)on;
}

/*
 * Increment user profiling counters.
 */
void
addupc(caddr_t pc, struct uprof *pbuf, int ticks)
{
	u_int indx;

	if (pc < (caddr_t)pbuf->pr_off)
		return;

	indx = pc - (caddr_t)pbuf->pr_off;
	indx = (indx * pbuf->pr_scale) >> 16;
	if (indx >= pbuf->pr_size)
		return;

	pbuf->pr_base[indx] += ticks;
}

/*
 * ffs -- vax ffs instruction
 */
int
ffs(u_long mask)
{
	int cnt;

	if (mask == 0)
		return 0;
	for (cnt = 1; !(mask & 1); cnt++)
		mask >>= 1;

	return cnt;
}

/*
 * Copy a null terminated string from one point to another.
 * Returns zero on success, ENOENT if maxlength exceeded.
 * If lencopied is non-zero, *lencopied gets the length of the copy
 * (including the null terminating byte).
 */
int
copystr(caddr_t src, caddr_t dest, u_int maxlength, u_int *lencopied)
{
	caddr_t dest0 = dest;
	int error = ENOENT;

	if (maxlength != 0) {
		while ((*dest++ = *src++) != '\0') {
			if (--maxlength == 0) {
				/* Failed. */
				goto done;
			}
		}
		/* Succeeded. */
		error = 0;
	}
done:
	if (lencopied != 0)
		*lencopied = dest - dest0;

	return error;
}

/*
 * Calculate the length of a string.
 */
size_t
strlen(const char *s)
{
	const char *s0 = s;

	while (*s++ != '\0')
		;

	return s - s0 - 1;
}

/*
 * Return 0 if a user address is valid.
 * There is only one memory region allowed for user: RAM.
 */
int
baduaddr(caddr_t addr)
{
	if (addr >= (caddr_t)__user_data_start &&
	    addr < (caddr_t)__user_data_end)
		return 0;

	return 1;
}

/*
 * Return 0 if a kernel address is valid.
 * There are two memory regions allowed for kernel: RAM and flash.
 */
int
badkaddr(caddr_t addr)
{
	if (addr >= (caddr_t)__kernel_data_start &&
	    addr < (caddr_t)__kernel_data_end)
		return 0;
	if (addr >= (caddr_t)__kernel_flash_start &&
	    addr < (caddr_t)__kernel_flash_end)
		return 0;

	return 1;
}

/*
 * Insert the specified element into a queue immediately after
 * the specified predecessor element.
 */
void
insque(void *element, void *predecessor)
{
	struct que {
		struct que *q_next;
		struct que *q_prev;
	};

	struct que *e = (struct que *)element;
	struct que *prev = (struct que *)predecessor;

	e->q_prev = prev;
	e->q_next = prev->q_next;
	prev->q_next->q_prev = e;
	prev->q_next = e;
}

/*
 * Remove the specified element from the queue.
 */
void
remque(void *element)
{
	struct que {
		struct que *q_next;
		struct que *q_prev;
	};

	struct que *e = (struct que *)element;

	e->q_prev->q_next = e->q_next;
	e->q_next->q_prev = e->q_prev;
}

/*
 * Compare strings.
 */
int
strncmp(const char *s1, const char *s2, size_t n)
{
	int ret, tmp;

	if (n == 0)
		return 0;

	do {
		ret = *s1++ - (tmp = *s2++);
	} while ((ret == 0) && (tmp != 0) && --n);

	return ret;
}

/* Nonzero if pointer is not aligned on a "sz" boundary. */
#define UNALIGNED(p, sz)	((u_int)(p) & ((sz) - 1))

/*
 * Copy data from the memory region pointed to by src0 to the memory
 * region pointed to by dst0.
 * If the regions overlap, the behavior is undefined.
 */
void
bcopy(const void *src0, void *dst0, size_t nbytes)
{
	u_char		*dst = dst0;
	const u_char	*src = src0;
	u_int		*aligned_dst;
	const u_int	*aligned_src;

	/* printf("bcopy (%08x, %08x, %d)\n", src0, dst0, nbytes); */
	/* If the size is small, or either SRC or DST is unaligned,
	 * then punt into the byte copy loop.  This should be rare. */
	if (nbytes >= 4 * sizeof(u_int) &&
	    !UNALIGNED(src, sizeof(u_int)) &&
	    !UNALIGNED(dst, sizeof(u_int))) {
		aligned_dst = (u_int *)dst;
		aligned_src = (const u_int *)src;

		/* Copy 4X unsigned words at a time if possible. */
		while (nbytes >= 4 * sizeof(u_int)) {
			*aligned_dst++ = *aligned_src++;
			*aligned_dst++ = *aligned_src++;
			*aligned_dst++ = *aligned_src++;
			*aligned_dst++ = *aligned_src++;
			nbytes -= 4 * sizeof(u_int);
		}

		/* Copy one unsigned word at a time if possible. */
		while (nbytes >= sizeof(u_int)) {
			*aligned_dst++ = *aligned_src++;
			nbytes -= sizeof(u_int);
		}

		/* Pick up any residual with a byte copier. */
		dst = (u_char *)aligned_dst;
		src = (const u_char *)aligned_src;
	}

	while (nbytes--)
		*dst++ = *src++;
}

void *
memcpy(void *dst, const void *src, size_t nbytes)
{
	bcopy(src, dst, nbytes);

	return dst;
}

/*
 * Fill the array with zeroes.
 */
void
bzero(void *dst0, size_t nbytes)
{
	u_char *dst;
	u_int *aligned_dst;

	dst = (u_char *)dst0;
	while (UNALIGNED(dst, sizeof(u_int))) {
		*dst++ = 0;
		if (--nbytes == 0)
			return;
	}

	if (nbytes >= sizeof(u_int)) {
		/*
		 * If we get this far, we know that nbytes is large
		 * and dst is word-aligned.
		 */
		aligned_dst = (u_int *)dst;

		while (nbytes >= 4 * sizeof(u_int)) {
			*aligned_dst++ = 0;
			*aligned_dst++ = 0;
			*aligned_dst++ = 0;
			*aligned_dst++ = 0;
			nbytes -= 4 * sizeof(u_int);
		}
		while (nbytes >= sizeof(u_int)) {
			*aligned_dst++ = 0;
			nbytes -= sizeof(u_int);
		}
		dst = (u_char *)aligned_dst;
	}

	/* Pick up the remainder with a bytewise loop. */
	while (nbytes--)
		*dst++ = 0;
}

/*
 * Compare not more than nbytes of data pointed to by m1 with
 * the data pointed to by m2.
 * Return an integer greater than, equal to or less than zero
 * according to whether the object pointed to by m1 is greater
 * than, equal to or less than the object pointed to by m2.
 */
int
bcmp(const void *m1, const void *m2, size_t nbytes)
{
	const u_char *s1 = (const u_char *)m1;
	const u_char *s2 = (const u_char *)m2;
	const u_int *aligned1, *aligned2;

	/*
	 * If the size is too small, or either pointer is unaligned,
	 * then we punt to the byte compare loop.
	 * Hopefully this will not turn up in inner loops.
	 */
	if (nbytes >= 4 * sizeof(u_int) &&
	    !UNALIGNED(s1, sizeof(u_int)) &&
	    !UNALIGNED(s2, sizeof(u_int))) {
		/* Otherwise, load and compare the blocks of memory one
		   word at a time. */
		aligned1 = (const u_int *)s1;
		aligned2 = (const u_int *)s2;
		while (nbytes >= sizeof(u_int)) {
			if (*aligned1 != *aligned2)
				break;
			aligned1++;
			aligned2++;
			nbytes -= sizeof(u_int);
		}

		/* Check remaining characters. */
		s1 = (const u_char *)aligned1;
		s2 = (const u_char *)aligned2;
	}
	while (nbytes--) {
		if (*s1 != *s2)
			return *s1 - *s2;
		s1++;
		s2++;
	}

	return 0;
}

int
copyout(caddr_t from, caddr_t to, u_int nbytes)
{
	/* printf("copyout(from=%p, to=%p, nbytes=%u)\n", from, to, nbytes); */
	if (baduaddr(to) || baduaddr(to + nbytes - 1))
		return EFAULT;
	bcopy(from, to, nbytes);

	return 0;
}

int
copyin(caddr_t from, caddr_t to, u_int nbytes)
{
	if (baduaddr(from) || baduaddr(from + nbytes - 1))
		return EFAULT;
	bcopy(from, to, nbytes);

	return 0;
}

