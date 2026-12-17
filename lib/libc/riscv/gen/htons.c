unsigned short htons(unsigned short x) { return (unsigned short)((x << 8) | (x >> 8)); }
unsigned short ntohs(unsigned short x) { return (unsigned short)((x << 8) | (x >> 8)); }
