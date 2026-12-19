/*
 * flstat - SPI flash statistics on the ESP32-C3 (sysctl machdep.flash).
 *	flstat		show the counters since the last reset
 *	flstat -z	show, then clear them
 *	flstat -f 0|1	read mode: 0 = READ at 20 MHz, 1 = FAST_READ at 40 MHz
 *	flstat -t	compare 64 KB of the root read both ways
 *	flstat -e 0|1	erase free swap sectors ahead while idle
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <machine/cpu.h>

struct flstat {
	unsigned rd_kb[2], rd_us[2];
	unsigned wr_kb[2], wr_us[2];
	unsigned sec_same, sec_noerase, sec_erase;
	unsigned erase_us, prog_us, cmp_us;
	unsigned fast;
	unsigned test_bad, test_slow_us, test_fast_us;
	unsigned pre_erase, pre_us;
};

static int mib[3] = { CTL_MACHDEP, CPU_FLASH, 0 };

static void
ms(const char *what, unsigned kb, unsigned us)
{
	printf("%-12s %6u KB %8u.%03u ms", what, kb, us / 1000, us % 1000);
	if (us)
		printf("  %u KB/s", (unsigned)((unsigned long long)kb * 1000000 / us));
	printf("\n");
}

int
main(int argc, char **argv)
{
	struct flstat f;
	size_t len = sizeof f;
	int z = 0, v;

	if (argc > 2 && (strcmp(argv[1], "-f") == 0 || strcmp(argv[1], "-e") == 0)) {
		v = atoi(argv[2]);
		mib[2] = argv[1][1] == 'f' ? FLASH_FAST : FLASH_PREERASE;
		if (sysctl(mib, 3, 0, 0, &v, sizeof v) < 0) {
			perror("sysctl");
			return 1;
		}
		return 0;
	}
	if (argc > 1 && strcmp(argv[1], "-t") == 0) {
		len = sizeof v;
		mib[2] = FLASH_TEST;
		if (sysctl(mib, 3, &v, &len, 0, 0) < 0) {
			perror("sysctl");
			return 1;
		}
		len = sizeof f;
		mib[2] = FLASH_STATS;
		sysctl(mib, 3, &f, &len, 0, 0);
		printf("64 KB read test: %u bad bytes; READ 20 MHz %u us, FAST_READ 40 MHz %u us\n",
		    f.test_bad, f.test_slow_us, f.test_fast_us);
		return v != 0;
	}
	if (argc > 1 && strcmp(argv[1], "-z") == 0)
		z = 1;
	mib[2] = FLASH_STATS;
	if (sysctl(mib, 3, &f, &len, z ? &z : 0, z ? sizeof z : 0) < 0) {
		perror("sysctl");
		return 1;
	}
	printf("read mode: %s\n", f.fast ? "FAST_READ 40 MHz" : "READ 20 MHz");
	ms("root read", f.rd_kb[0], f.rd_us[0]);
	ms("root write", f.wr_kb[0], f.wr_us[0]);
	ms("swap read", f.rd_kb[1], f.rd_us[1]);
	ms("swap write", f.wr_kb[1], f.wr_us[1]);
	printf("4 KB sectors: %u unchanged, %u programmed only, %u erased\n",
	    f.sec_same, f.sec_noerase, f.sec_erase);
	printf("write time: compare %u ms, erase %u ms, program %u ms\n",
	    f.cmp_us / 1000, f.erase_us / 1000, f.prog_us / 1000);
	printf("erased ahead while idle: %u sectors, %u ms\n", f.pre_erase, f.pre_us / 1000);
	return 0;
}
