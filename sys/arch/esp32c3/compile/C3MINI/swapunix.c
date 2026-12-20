#include <sys/param.h>
#include <sys/conf.h>
dev_t	rootdev = makedev(0, 0);	/* fl0a: flash root */
dev_t	dumpdev = makedev(0, 1);	/* fl0b */
dev_t	swapdev = makedev(0, 1);	/* fl0b: flash swap */
