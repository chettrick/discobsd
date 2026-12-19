/*
 * Block device "fl" on the ESP32-S3's SPI flash: the root file system and
 * swap live in raw flash, read and written through SPI1 (spiflash.c).
 * Minor 0 = root (FL_ROOT_OFF, FL_ROOT_KB), minor 1 = swap.
 * Writes are read-modify-write of 4 KB sectors.  No wear levelling yet.
 */
#include <sys/param.h>
#include <sys/systm.h>
#include <sys/buf.h>
#include <sys/errno.h>
#include <sys/conf.h>
#include <sys/dk.h>
#include <sys/map.h>
#include "spiflash.h"

#ifndef FL_ROOT_OFF
#define	FL_ROOT_OFF	0x100000	/* 1 MB: after the kernel image */
#endif
#ifndef FL_ROOT_KB
#define	FL_ROOT_KB	5120		/* 5 MB root */
#endif
#ifndef FL_SWAP_KB
#define	FL_SWAP_KB	1024		/* 1 MB swap after the root */
#endif

static u_char secbuf[4096];
struct flstat flstat;

/*
 * Erase-ahead for swap: a swap sector that needed an erase when written is
 * likely to change again next time.  Once it is free, idle() erases it, so
 * the next swap-out only programs it (no erase on the critical path).
 * Sectors whose data did not change are left alone, so they keep matching.
 */
#define	SWSEC		(FL_SWAP_KB / 4)
#define	SWBASE		(FL_ROOT_OFF + FL_ROOT_KB * 1024)
static u_char swdirty[(SWSEC + 7) / 8];
int fl_preerase = 1;

#define US(c)	((c) / (CPU_KHZ / 1000))	/* CPU cycles -> microseconds */

static u_int
fl_base(dev_t dev, u_int *kb)
{
	if (minor(dev) == 0) {
		*kb = FL_ROOT_KB;
		return FL_ROOT_OFF;
	}
	*kb = FL_SWAP_KB;
	return FL_ROOT_OFF + FL_ROOT_KB * 1024;
}

int fl_selftest(void);

int
flopen(dev_t dev, int flag, int mode)
{
	static int tested;

	if (!tested) {			/* first open (root mount): try 40 MHz reads */
		tested = 1;
		if (fl_selftest() == 0) {
			spiflash_fast = 1;
			printf("fl0: FAST_READ at 40 MHz (64 KB read check passed)\n");
		} else
			printf("fl0: READ at 20 MHz (%u bytes differed at 40 MHz)\n", flstat.test_bad);
	}
	return minor(dev) < 2 ? 0 : ENXIO;
}

int
flclose(dev_t dev, int flag, int mode)
{
	return 0;
}

daddr_t
flsize(dev_t dev)
{
	u_int kb;

	fl_base(dev, &kb);
	return kb;		/* in DEV_BSIZE (1 KB) blocks */
}

int
flioctl(dev_t dev, u_int cmd, caddr_t addr, int flag)
{
	return EINVAL;
}

/*
 * Write through 4 KB sectors: read the sector, leave it alone if the data
 * is already there, program without erasing if only 1 -> 0 bit changes are
 * needed, otherwise erase and program the whole sector.
 */
static void
fl_write(u_int addr, const u_char *p, u_int len, int swap)
{
	u_int c0, c1;

	while (len) {
		u_int sec = addr & ~4095u, off = addr - sec, n = 4096 - off, i, clr = 1;

		if (n > len)
			n = len;
		c0 = spiflash_cycles();
		spiflash_read_mode(sec, secbuf, 4096, 0);	/* always the safe mode: this is written back */
		c1 = spiflash_cycles();
		flstat.cmp_us += US(c1 - c0);
		if (bcmp(secbuf + off, p, n) == 0) {
			flstat.sec_same++;
		} else {
			for (i = 0; i < n; i++)
				if ((secbuf[off + i] & p[i]) != p[i]) {
					clr = 0;
					break;
				}
			c0 = spiflash_cycles();
			if (clr) {
				flstat.sec_noerase++;
				spiflash_write(addr, p, n);
			} else {
				flstat.sec_erase++;
				if (swap)
					swdirty[(sec - SWBASE) >> 15] |= 1 << ((sec - SWBASE) >> 12 & 7);
				bcopy(p, secbuf + off, n);
				spiflash_erase4k(sec);
				c1 = spiflash_cycles();
				flstat.erase_us += US(c1 - c0);
				c0 = c1;
				spiflash_write(sec, secbuf, 4096);
			}
			flstat.prog_us += US(spiflash_cycles() - c0);
		}
		addr += n; p += n; len -= n;
	}
}

/* Called from idle() with interrupts on: erase one free, dirty swap sector. */
int
fl_idle(void)
{
	struct mapent *ep;
	u_int s, blk, c0;

	if (!fl_preerase)
		return 0;
	for (s = 0; s < SWSEC; s++) {
		if ((swdirty[s >> 3] & (1 << (s & 7))) == 0)
			continue;
		blk = s * 4;
		for (ep = swapmap[0].m_map; ep->m_size; ep++)
			if (ep->m_addr <= blk && blk + 4 <= ep->m_addr + ep->m_size)
				break;
		if (ep->m_size == 0)
			continue;		/* (partly) in use */
		swdirty[s >> 3] &= ~(1 << (s & 7));
		c0 = spiflash_cycles();
		spiflash_erase4k(SWBASE + s * 4096);
		flstat.pre_erase++;
		flstat.pre_us += US(spiflash_cycles() - c0);
		return 1;
	}
	return 0;
}

/* Compare 64 KB of the root read both ways (sysctl machdep.flash.test). */
int
fl_selftest(void)
{
	static u_char b2[512];
	u_int a, i, bad = 0, ts = 0, tf = 0, c0;

	for (a = FL_ROOT_OFF; a < FL_ROOT_OFF + 65536; a += 512) {
		c0 = spiflash_cycles();
		spiflash_read_mode(a, secbuf, 512, 0);
		ts += spiflash_cycles() - c0;
		c0 = spiflash_cycles();
		spiflash_read_mode(a, b2, 512, 1);
		tf += spiflash_cycles() - c0;
		for (i = 0; i < 512; i++)
			if (secbuf[i] != b2[i])
				bad++;
	}
	flstat.test_bad = bad;
	flstat.test_slow_us = US(ts);
	flstat.test_fast_us = US(tf);
	return bad;
}

void
flstrategy(struct buf *bp)
{
	u_int kb, base = fl_base(bp->b_dev, &kb);
	long nblk = btod(bp->b_bcount);
	int s;

	if (bp->b_blkno + nblk > (long)kb) {
		if (bp->b_blkno == (long)kb) {
			bp->b_resid = bp->b_bcount;
			biodone(bp);
			return;
		}
		nblk = kb - bp->b_blkno;
		if (nblk <= 0) {
			bp->b_error = EINVAL;
			bp->b_flags |= B_ERROR;
			biodone(bp);
			return;
		}
		bp->b_bcount = nblk << DEV_BSHIFT;
	}
	s = splbio();
	{
		u_int c0 = spiflash_cycles(), m = minor(bp->b_dev) ? 1 : 0;

		if (bp->b_flags & B_READ) {
			spiflash_read(base + bp->b_blkno * DEV_BSIZE, bp->b_addr, bp->b_bcount);
			flstat.rd_kb[m] += bp->b_bcount >> 10;
			flstat.rd_us[m] += US(spiflash_cycles() - c0);
		} else {
			fl_write(base + bp->b_blkno * DEV_BSIZE, (u_char *)bp->b_addr, bp->b_bcount, m);
			flstat.wr_kb[m] += bp->b_bcount >> 10;
			flstat.wr_us[m] += US(spiflash_cycles() - c0);
		}
	}
	bp->b_resid = 0;
	biodone(bp);
	splx(s);
}
