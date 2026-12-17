unsigned long htonl(unsigned long x) { return __builtin_bswap32(x); }
unsigned long ntohl(unsigned long x) { return __builtin_bswap32(x); }
