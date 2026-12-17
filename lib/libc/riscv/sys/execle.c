#include <unistd.h>
#include <stdarg.h>

int
execle (const char *name, const char *arg, ...)
{
	const char *argv[64];
	char **envp;
	va_list ap;
	int n = 0;

	argv[n++] = arg;
	va_start (ap, arg);
	if (arg != 0)
		while (n < 63 && (argv[n++] = va_arg (ap, const char *)) != 0)
			continue;
	argv[n] = 0;
	envp = va_arg (ap, char **);
	va_end (ap);
	return execve (name, (char *const *) argv, envp);
}
