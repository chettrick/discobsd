void spiflash_read(unsigned addr, void *buf, unsigned len);
void spiflash_write(unsigned addr, const void *buf, unsigned len);
void spiflash_erase4k(unsigned addr);
unsigned spiflash_id(void);
