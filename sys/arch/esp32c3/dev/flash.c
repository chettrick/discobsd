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

int
flopen(dev_t dev, int flag, int mode)
{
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

static void
fl_write(u_int addr, const u_char *p, u_int len)
{
	while (len) {
		u_int sec = addr & ~4095u, off = addr - sec, n = 4096 - off;

		if (n > len)
			n = len;
		spiflash_read(sec, secbuf, 4096);
		if (bcmp(secbuf + off, p, n) != 0) {
			bcopy(p, secbuf + off, n);
			spiflash_erase4k(sec);
			spiflash_write(sec, secbuf, 4096);
		}
		addr += n; p += n; len -= n;
	}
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
	if (bp->b_flags & B_READ)
		spiflash_read(base + bp->b_blkno * DEV_BSIZE, bp->b_addr, bp->b_bcount);
	else
		fl_write(base + bp->b_blkno * DEV_BSIZE, (u_char *)bp->b_addr, bp->b_bcount);
	bp->b_resid = 0;
	biodone(bp);
	splx(s);
}
