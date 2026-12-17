/* call0 replacements for libgcc 64-bit helpers (toolchain libgcc is windowed). */
/*
 * 64-bit helpers normally taken from libgcc.  The toolchain's libgcc is
 * built for the windowed ABI, so call0 versions are supplied here.
 */
typedef unsigned long long u64;
typedef long long s64;

static u64
udivmod(u64 n, u64 d, u64 *rem)
{
	u64 q = 0, r = 0;
	int i;

	if (d == 0) {
		if (rem) *rem = n;
		return ~0ULL;
	}
	if ((n >> 32) == 0 && (d >> 32) == 0) {
		unsigned nn = n, dd = d;
		if (rem) *rem = nn % dd;
		return nn / dd;
	}
	for (i = 63; i >= 0; i--) {
		r = (r << 1) | ((n >> i) & 1);
		if (r >= d) {
			r -= d;
			q |= 1ULL << i;
		}
	}
	if (rem) *rem = r;
	return q;
}

u64 __udivdi3(u64 n, u64 d) { return udivmod(n, d, 0); }
u64 __umoddi3(u64 n, u64 d) { u64 r; udivmod(n, d, &r); return r; }
s64 __divdi3(s64 n, s64 d)
{
	int neg = (n < 0) ^ (d < 0);
	u64 q = udivmod(n < 0 ? -(u64)n : n, d < 0 ? -(u64)d : d, 0);
	return neg ? -(s64)q : (s64)q;
}
s64 __moddi3(s64 n, s64 d)
{
	u64 r;
	udivmod(n < 0 ? -(u64)n : n, d < 0 ? -(u64)d : d, &r);
	return n < 0 ? -(s64)r : (s64)r;
}

typedef union { u64 v; struct { unsigned lo, hi; } w; } dw;

u64
__ashldi3(u64 a, int b)
{
	dw x, r;
	x.v = a;
	if (b == 0)
		return a;
	if (b >= 32) {
		r.w.lo = 0;
		r.w.hi = x.w.lo << (b - 32);
	} else {
		r.w.lo = x.w.lo << b;
		r.w.hi = (x.w.hi << b) | (x.w.lo >> (32 - b));
	}
	return r.v;
}

u64
__lshrdi3(u64 a, int b)
{
	dw x, r;
	x.v = a;
	if (b == 0)
		return a;
	if (b >= 32) {
		r.w.hi = 0;
		r.w.lo = x.w.hi >> (b - 32);
	} else {
		r.w.hi = x.w.hi >> b;
		r.w.lo = (x.w.lo >> b) | (x.w.hi << (32 - b));
	}
	return r.v;
}

s64
__ashrdi3(s64 a, int b)
{
	dw x, r;
	x.v = a;
	if (b == 0)
		return a;
	if (b >= 32) {
		r.w.hi = (int)x.w.hi >> 31;
		r.w.lo = (int)x.w.hi >> (b - 32);
	} else {
		r.w.hi = (int)x.w.hi >> b;
		r.w.lo = (x.w.lo >> b) | (x.w.hi << (32 - b));
	}
	return r.v;
}
