/*
 * bsdfetch -- system readings beside the BSD daemon, for 2.11BSD/DiscoBSD
 * on the ESP32-S3 (Vicharak Shrike-Fi) and ESP32-C3. Standard calls only: sysctl,
 * statfs, utmp, time. Usage: bsdfetch [-p] (-p: no colour)
 */
#include <sys/param.h>
#include <sys/sysctl.h>
#include <sys/mount.h>
#include <sys/time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <utmp.h>

static const char *logo[] = {
	"        ,        ,         ",
	"       /(        )`        ",
	"       \\ \\___   / |        ",
	"       /- _  `-/  '        ",
	"      (/\\/ \\ \\   /\\        ",
	"      / /   | `    \\       ",
	"      O O   ) /    |       ",
	"      `-^--'`<     '       ",
	"     (_.)  _  )   /        ",
	"      `.___/`    /         ",
	"        `-----' /          ",
	"<----.     __ / __   \\     ",
	"<----|====O)))==) \\) /==== ",
	"<----'    `--' `.__,' \\    ",
	"             |        |    ",
	"              \\       /    ",
};
#define NLOGO	(sizeof(logo) / sizeof(logo[0]))

static int color = 1;
static char lines[20][96];
static int nl;

static void
add(const char *key, const char *val)
{
	if (nl >= 20)
		return;
	if (key == NULL)
		snprintf(lines[nl++], sizeof(lines[0]), "%s", val);
	else if (color)
		snprintf(lines[nl++], sizeof(lines[0]), "\033[1;31m%s\033[0m %s", key, val);
	else
		snprintf(lines[nl++], sizeof(lines[0]), "%s %s", key, val);
}

static void
sstr(int a, int b, char *buf, size_t len)
{
	int mib[2];

	mib[0] = a; mib[1] = b;
	buf[0] = 0;
	if (sysctl(mib, 2, buf, &len, NULL, 0) < 0)
		strcpy(buf, "?");
}

static long
slong(int a, int b)
{
	int mib[2];
	long v = 0;
	size_t len = sizeof(v);

	mib[0] = a; mib[1] = b;
	if (sysctl(mib, 2, &v, &len, NULL, 0) < 0)
		return -1;
	return v;
}

int
main(int argc, char **argv)
{
	char host[64], ost[32], osr[32], osv[128], mach[32], arch[32], model[64], buf[96], *p;
	struct timeval bt;
	struct statfs sf;
	struct utmp ut;
	size_t len;
	int mib[2], i, users, fd;
	long t, up, phys, user;

	if (argc > 1 && strcmp(argv[1], "-p") == 0)
		color = 0;
	sstr(CTL_KERN, KERN_HOSTNAME, host, sizeof(host));
	sstr(CTL_KERN, KERN_OSTYPE, ost, sizeof(ost));
	sstr(CTL_KERN, KERN_OSRELEASE, osr, sizeof(osr));
	sstr(CTL_KERN, KERN_OSVERSION, osv, sizeof(osv));
	sstr(CTL_HW, HW_MACHINE, mach, sizeof(mach));
	sstr(CTL_HW, HW_MACHINE_ARCH, arch, sizeof(arch));
	sstr(CTL_HW, HW_MODEL, model, sizeof(model));
	phys = slong(CTL_HW, HW_PHYSMEM);
	user = slong(CTL_HW, HW_USERMEM);

	p = getlogin();
	if (p == NULL)
		p = getenv("USER");
	snprintf(buf, sizeof(buf), color ? "\033[1;31m%s\033[0m@\033[1;31m%s\033[0m" : "%s@%s",
	    p ? p : "root", host);
	add(NULL, buf);
	add(NULL, "-----------------------");
	snprintf(buf, sizeof(buf), "%s %s", ost, osr);
	add("OS:      ", buf);
	if ((p = strchr(osv, '\n')) != NULL)
		*p = 0;
	add("Kernel:  ", osv);
	mib[0] = CTL_KERN; mib[1] = KERN_BOOTTIME; len = sizeof(bt);
	if (sysctl(mib, 2, &bt, &len, NULL, 0) >= 0) {	/* this port returns the byte count */
		struct timeval now;
		gettimeofday(&now, NULL);
		t = now.tv_sec;
		up = t - bt.tv_sec;
		if (up < 0)
			up = 0;
		if (up >= 86400)
			snprintf(buf, sizeof(buf), "%ld d %ld h %ld min", up / 86400, up / 3600 % 24, up / 60 % 60);
		else
			snprintf(buf, sizeof(buf), "%ld h %ld min %ld s", up / 3600, up / 60 % 60, up % 60);
		add("Uptime:  ", buf);
	}
	snprintf(buf, sizeof(buf), "%s (%s)", mach, arch);
	add("Machine: ", buf);
	add("CPU:     ", model);
	snprintf(buf, sizeof(buf), "%ld KB per process / %ld KB SRAM", user / 1024, phys / 1024);
	add("Memory:  ", buf);
	if (statfs("/", &sf) == 0) {
		snprintf(buf, sizeof(buf), "%ld / %ld KB used (flash)",
		    (long)(sf.f_blocks - sf.f_bfree) * (sf.f_bsize / 512) / 2,
		    (long)sf.f_blocks * (sf.f_bsize / 512) / 2);
		add("Disk /:  ", buf);
	}
	#ifdef __riscv
	add("Board:   ", "ESP32-C3-MINI-1 (DevKitM-1)");
#else
	add("Board:   ", "Vicharak Shrike-Fi (ESP32-S3FN8)");
#endif
	p = getenv("SHELL");
	add("Shell:   ", p ? p : "/bin/sh");
	p = getenv("TERM");
	add("Terminal:", p ? p : "console 115200 baud");
	users = 0;
	if ((fd = open("/var/run/utmp", 0)) >= 0 || (fd = open("/etc/utmp", 0)) >= 0) {
		while (read(fd, &ut, sizeof(ut)) == sizeof(ut))
			if (ut.ut_name[0])
				users++;
		close(fd);
	}
	snprintf(buf, sizeof(buf), "%d logged in", users);
	add("Users:   ", buf);
	if (color) {
		buf[0] = 0;
		for (i = 0; i < 8; i++) {
			p = buf + strlen(buf);
			snprintf(p, sizeof(buf) - (p - buf), "\033[4%dm  ", i);
		}
		strcat(buf, "\033[0m");
		add(NULL, "");
		add(NULL, buf);
	}

	printf("\n");
	for (i = 0; i < (int)NLOGO || i < nl; i++) {
		if (color)
			printf("\033[31m%s\033[0m", i < (int)NLOGO ? logo[i] : "                           ");
		else
			printf("%s", i < (int)NLOGO ? logo[i] : "                           ");
		printf("  %s\n", i < nl ? lines[i] : "");
	}
	printf("\n");
	return 0;
}
