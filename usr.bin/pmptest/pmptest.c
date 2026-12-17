/* pmptest: fork children that read/write addresses outside user RAM;
 * each must die with a signal while the kernel keeps running. */
#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <signal.h>

static struct { const char *what; unsigned addr; int wr; } t[] = {
	{ "kernel data (DRAM 0x3FC94000) read",  0x3FC94000, 0 },
	{ "kernel data (DRAM 0x3FC94000) write", 0x3FC94000, 1 },
	{ "kernel text (IRAM 0x40380000) read",  0x40380000, 0 },
	{ "u-area (0x3FCA0000) write",           0x3FCA0000, 1 },
	{ "UART0 peripheral (0x60000000) read",  0x60000000, 0 },
	{ "SYSTIMER (0x60023000) write",         0x60023000, 1 },
	{ "user RAM (0x3FCD0000) read",          0x3FCD0000, 0 },
};

int
main(void)
{
	int i, st, pass = 0, n = sizeof t / sizeof t[0];

	for (i = 0; i < n; i++) {
		int pid = fork();
		if (pid == 0) {
			volatile unsigned *p = (volatile unsigned *)t[i].addr;
			if (t[i].wr) *p = 0; else (void)*p;
			_exit(0);
		}
		wait(&st);
		int expect = t[i].addr != 0x3FCD0000;
		int got = WIFSIGNALED(st);
		printf("%-40s %s", t[i].what, got ? "signal" : "no fault");
		if (got) printf(" %d", WTERMSIG(st));
		printf("  %s\n", got == expect ? "OK" : "FAIL");
		pass += got == expect;
	}
	printf("pmptest: %d/%d OK\n", pass, n);
	return pass != n;
}
