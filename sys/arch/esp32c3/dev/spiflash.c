/* Direct SPI1 (SPIMEM1) flash access for the ESP32-S3, user-command mode, no ROM calls.
 * Register offsets: ESP-IDF soc/esp32s3/register/soc/spi_mem_reg.h. */
#include "spiflash.h"
#define SPI1		0x60002000u
#define REG(o)		(*(volatile unsigned *)(SPI1 + (o)))
#define CMD		REG(0x00)
#define ADDR		REG(0x04)
#define CTRL		REG(0x08)
#define CLOCK		REG(0x14)
#define USER		REG(0x18)
#define USER1		REG(0x1c)
#define USER2		REG(0x20)
#define MOSI_DLEN	REG(0x24)
#define MISO_DLEN	REG(0x28)
#define W(i)		REG(0x58 + 4 * (i))
#define CMD_USR		(1u << 18)
#define U_COMMAND	(1u << 31)
#define U_ADDR		(1u << 30)
#define U_MISO		(1u << 28)
#define U_MOSI		(1u << 27)
#define U_DUMMY		(1u << 29)

int spiflash_fast;		/* reads: 0 = READ 0x03 at 20 MHz, 1 = FAST_READ 0x0B at 40 MHz */

static void
xfer(unsigned op, int addr, const unsigned char *out, unsigned outlen, unsigned char *in, unsigned inlen)
{
	unsigned u = U_COMMAND, i, w = 0;
	int fast = (op == 0x0b);

	while (CMD != 0)
		;
	CTRL = 0;
	if (fast)
		CLOCK = (1u << 16) | (0u << 8) | 1u;	/* 80/2 = 40 MHz */
	else
		CLOCK = (3u << 16) | (1u << 8) | 3u;	/* 80/4 = 20 MHz */
	USER2 = (7u << 28) | op;
	if (addr >= 0) {
		u |= U_ADDR;
		USER1 = (23u << 26) | (fast ? 7u : 0u);	/* 24 address bits, 8 dummy clocks for 0x0B */
		ADDR = (unsigned)addr;
		if (fast)
			u |= U_DUMMY;
	}
	if (outlen) {
		u |= U_MOSI;
		MOSI_DLEN = outlen * 8 - 1;
		for (i = 0; i < (outlen + 3) / 4; i++) {
			w = 0;
			for (int b = 0; b < 4 && 4 * i + b < outlen; b++)
				w |= (unsigned)out[4 * i + b] << (8 * b);
			W(i) = w;
		}
	}
	if (inlen) {
		u |= U_MISO;
		MISO_DLEN = inlen * 8 - 1;
	}
	USER = u;
	CMD = CMD_USR;
	while (CMD != 0)
		;
	for (i = 0; i < inlen; i++) {
		if ((i & 3) == 0)
			w = W(i / 4);
		in[i] = (unsigned char)(w >> (8 * (i & 3)));
	}
}

static void
wait_ready(void)
{
	unsigned char sr;

	do
		xfer(0x05, -1, 0, 0, &sr, 1);
	while (sr & 1);
}

void
spiflash_read_mode(unsigned addr, void *buf, unsigned len, int fast)
{
	unsigned char *p = buf;
	unsigned n, op = fast ? 0x0b : 0x03;

	while (len) {
		n = len > 64 ? 64 : len;
		xfer(op, (int)addr, 0, 0, p, n);
		addr += n; p += n; len -= n;
	}
}

void
spiflash_read(unsigned addr, void *buf, unsigned len)
{
	spiflash_read_mode(addr, buf, len, spiflash_fast);
}

void
spiflash_erase4k(unsigned addr)
{
	xfer(0x06, -1, 0, 0, 0, 0);
	xfer(0x20, (int)addr, 0, 0, 0, 0);
	wait_ready();
}

void
spiflash_write(unsigned addr, const void *buf, unsigned len)
{
	const unsigned char *p = buf;
	unsigned n;

	while (len) {
		n = 64 - (addr & 63);
		if (n > len)
			n = len;
		xfer(0x06, -1, 0, 0, 0, 0);
		xfer(0x02, (int)addr, p, n, 0, 0);
		wait_ready();
		addr += n; p += n; len -= n;
	}
}

unsigned
spiflash_id(void)
{
	unsigned char id[3];

	xfer(0x9f, -1, 0, 0, id, 3);
	return id[0] << 16 | id[1] << 8 | id[2];
}
