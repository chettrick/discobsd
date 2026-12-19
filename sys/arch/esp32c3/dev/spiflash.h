void spiflash_read(unsigned addr, void *buf, unsigned len);
void spiflash_write(unsigned addr, const void *buf, unsigned len);
void spiflash_erase4k(unsigned addr);
unsigned spiflash_id(void);
void spiflash_read_mode(unsigned addr, void *buf, unsigned len, int fast);
extern int spiflash_fast;
static inline unsigned spiflash_cycles(void) { unsigned v; __asm volatile ("csrr %0, 0x7e2" : "=r"(v)); return v; }

/* Flash statistics (sysctl machdep.flash): index 0 = root, 1 = swap. */
struct flstat {
	unsigned rd_kb[2], rd_us[2];	/* reads */
	unsigned wr_kb[2], wr_us[2];	/* writes (incl. read-compare, erase, program) */
	unsigned sec_same;		/* 4 KB sectors left alone: data already there */
	unsigned sec_noerase;		/* programmed without an erase (only 1 -> 0 bits) */
	unsigned sec_erase;		/* erased and programmed */
	unsigned erase_us, prog_us, cmp_us;
	unsigned fast;			/* read mode */
	unsigned test_bad, test_slow_us, test_fast_us;	/* last self-test: mismatching bytes, times for 64 KB */
	unsigned pre_erase, pre_us;	/* swap sectors erased ahead while idle */
};
extern int fl_preerase;
int fl_idle(void);
extern struct flstat flstat;
