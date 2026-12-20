/*
 * Console on UART0 of the ESP32-S3 (CH9102 bridge on the Shrike-Fi).
 * Output is written straight into the TX FIFO; input is polled from the
 * clock interrupt (uart_poll), so no interrupt matrix setup is needed.
 */
#include <sys/param.h>
#include <sys/conf.h>
#include <sys/user.h>
#include <sys/ioctl.h>
#include <sys/tty.h>
#include <sys/systm.h>
#include <sys/kernel.h>

#define	UART0_FIFO	(*(volatile u_int *)0x60000000)
#define	UART0_STATUS	(*(volatile u_int *)0x6000001c)
#define	RXCNT()		(UART0_STATUS & 0x3ff)
#define	TXCNT()		((UART0_STATUS >> 16) & 0x3ff)

struct tty uartttys[1];
void uartstart(struct tty *tp);

void
uart_init(void)
{
	uartttys[0].t_addr = (caddr_t)1;
}

void
uart_putc_raw(int c)
{
	while (TXCNT() >= 120)
		;
	UART0_FIFO = c & 0xff;
}

void
uartputc(dev_t dev, char c)
{
	int s = spltty();

	uart_putc_raw(c);
	splx(s);
}

char
uartgetc(dev_t dev)
{
	while (RXCNT() == 0)
		;
	return UART0_FIFO & 0xff;
}

/* Called from the clock interrupt. */
void
uart_poll(void)
{
	struct tty *tp = &uartttys[0];

	while (RXCNT() != 0) {
		int c = UART0_FIFO & 0xff;
		if (tp->t_state & TS_ISOPEN)
			ttyinput(c, tp);
	}
	if (tp->t_outq.c_cc != 0 && !(tp->t_state & TS_TTSTOP))
		uartstart(tp);
}

void
uartstart(struct tty *tp)
{
	int s = spltty();

	if (tp->t_state & (TS_TIMEOUT | TS_BUSY | TS_TTSTOP)) {
		splx(s);
		return;
	}
	while (tp->t_outq.c_cc != 0 && TXCNT() < 120)
		UART0_FIFO = getc(&tp->t_outq) & 0xff;
	ttyowake(tp);
	splx(s);
}

int
uartopen(dev_t dev, int flag, int mode)
{
	struct tty *tp = &uartttys[0];

	if (minor(dev) != 0)
		return ENXIO;
	tp->t_oproc = uartstart;
	if ((tp->t_state & TS_ISOPEN) == 0) {
		if (tp->t_ispeed == 0) {
			tp->t_ispeed = B115200;
			tp->t_ospeed = B115200;
		}
		ttychars(tp);
		tp->t_state = TS_ISOPEN | TS_CARR_ON;
		tp->t_flags = ECHO | XTABS | CRMOD | CRTBS | CRTERA | CTLECH | CRTKIL;
	}
	if ((tp->t_state & TS_XCLUDE) && u.u_uid != 0)
		return EBUSY;
	return ttyopen(dev, tp);
}

int
uartclose(dev_t dev, int flag, int mode)
{
	struct tty *tp = &uartttys[0];

	ttywflush(tp);
	ttyclose(tp);
	return 0;
}

int
uartread(dev_t dev, struct uio *uio, int flag)
{
	return ttread(&uartttys[0], uio, flag);
}

int
uartwrite(dev_t dev, struct uio *uio, int flag)
{
	return ttwrite(&uartttys[0], uio, flag);
}

int
uartselect(dev_t dev, int rw)
{
	return ttyselect(&uartttys[0], rw);
}

int
uartioctl(dev_t dev, u_int cmd, caddr_t addr, int flag)
{
	int error = ttioctl(&uartttys[0], cmd, addr, flag);

	return error < 0 ? ENOTTY : error;
}
