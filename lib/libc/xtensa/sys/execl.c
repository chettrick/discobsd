/* Portable execl: arguments arrive in registers under the Xtensa call0 ABI. */
#include <unistd.h>
#include <stdarg.h>

extern char **environ;

int
execl (const char *name, const char *arg, ...)
{
	const char *argv[64];
	va_list ap;
	int n = 0;

	argv[n++] = arg;
	va_start (ap, arg);
	while (arg != 0 && n < 63 && (argv[n++] = va_arg (ap, const char *)) != 0)
		continue;
	va_end (ap);
	argv[n] = 0;
	return execve (name, (char *const *) argv, environ);
}
