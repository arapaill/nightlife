/* Conway's Life on a 13x8 torus. A board is one 128-bit vector: a byte per column, bytes 13-15 zero. */
#pragma once
#include <stdint.h>
typedef uint8_t bv __attribute__((vector_size(16)));
typedef uint64_t bq __attribute__((vector_size(16)));
#define W     13
#define H     8
#define CELLS (W * H)

static const bv SHL = {12, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 13, 13};
static const bv SHR = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 0, 13, 13, 13};

static inline __attribute__((always_inline)) bv step(bv c)
{
	bv u = (c << 1) | (c >> 7), d = (c >> 1) | (c << 7);
	bv a = u ^ d, b = u & d;       /* above + below */
	bv s = a ^ c, m = b | (a & c); /* whole column of 3 */
	bv sl = __builtin_shuffle(s, SHL), ml = __builtin_shuffle(m, SHL);
	bv sr = __builtin_shuffle(s, SHR), mr = __builtin_shuffle(m, SHR);
	bv t = a ^ sl, o = t ^ sr, k = (a & sl) | (t & sr);
	bv x = b ^ ml, y = b & ml, p = mr ^ k, q = mr & k;
	return (o | c) & (x ^ p) &
	       ~(y | q); /* exactly one pair, plus an odd one or a live centre */
}

static inline int eq(bv a, bv b)
{
	bq d = (bq)(a ^ b);
	return !(d[0] | d[1]);
}

static inline int pop(bv a)
{
	bq q = (bq)a;
	return __builtin_popcountll(q[0]) + __builtin_popcountll(q[1]);
}

static inline int get(bv b, int x, int y)
{
	return (b[x] >> y) & 1;
}

static inline bv naive_step(bv c)
{
	bv r = {0};
	for (int x = 0; x < W; x++)
		for (int y = 0; y < H; y++) {
			int n = 0;
			for (int dx = -1; dx <= 1; dx++)
				for (int dy = -1; dy <= 1; dy++)
					if (dx || dy)
						n += get(c, (x + dx + W) % W, (y + dy + H) % H);
			if (n == 3 || (n == 2 && get(c, x, y)))
				r[x] |= 1 << y;
		}
	return r;
}

/* Brent: *mu = generations before the cycle, returns the cycle length. */
static inline uint32_t cycle(bv x0, uint32_t *mu)
{
	uint32_t pw = 1, lam = 1, n = 0;
	bv t = x0, h = step(x0);
	while (!eq(t, h)) {
		if (pw == lam) {
			t = h;
			pw *= 2;
			lam = 0;
		}
		h = step(h);
		lam++;
	}
	t = h = x0;
	for (uint32_t i = 0; i < lam; i++)
		h = step(h);
	while (!eq(t, h)) {
		t = step(t);
		h = step(h);
		n++;
	}
	*mu = n;
	return lam;
}

/* Upper bound on the age of four boards, in steps of 12. Interleaving them keeps the A53 pipeline full. */
static inline void ages4(const bv in[4], uint32_t age[4])
{
	bv c0 = in[0], c1 = in[1], c2 = in[2], c3 = in[3], s[4] = {c0, c1, c2, c3};
	uint32_t g = 0, next = 48, left = 15, five = 0;
	while (left) {
		for (int i = 0; i < 12; i++) {
			c0 = step(c0);
			c1 = step(c1);
			c2 = step(c2);
			c3 = step(c3);
		}
		g += 12;
		if ((left & 1) && eq(c0, s[0])) {
			age[0] = g;
			left &= ~1;
		}
		if ((left & 2) && eq(c1, s[1])) {
			age[1] = g;
			left &= ~2;
		}
		if ((left & 4) && eq(c2, s[2])) {
			age[2] = g;
			left &= ~4;
		}
		if ((left & 8) && eq(c3, s[3])) {
			age[3] = g;
			left &= ~8;
		}
		/* Lone glider: 5 cells at two checks in a row. Its cycle is 416 long, do not wait for it. */
		uint32_t f = (pop(c0) == 5) | (pop(c1) == 5) << 1 | (pop(c2) == 5) << 2 |
			     (pop(c3) == 5) << 3;
		for (uint32_t e = f & five & left; e; e &= e - 1)
			age[__builtin_ctz(e)] = g;
		left &= ~(f & five);
		five = f;
		if (g >= next) {
			s[0] = c0;
			s[1] = c1;
			s[2] = c2;
			s[3] = c3;
			next += next / 2;
			next -= next % 12;
		}
	}
}

struct rng {
	uint64_t s[2];
};

static inline uint64_t rnd(struct rng *r) /* xorshift128+ */
{
	uint64_t a = r->s[0], b = r->s[1];
	r->s[0] = b;
	a ^= a << 23;
	r->s[1] = a ^ b ^ (a >> 17) ^ (b >> 26);
	return r->s[1] + b;
}

static inline void seed(struct rng *r, uint64_t k)
{
	for (int i = 0; i < 2; i++) {
		uint64_t z = (k += 0x9E3779B97F4A7C15ull);
		z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
		z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
		r->s[i] = z ^ (z >> 31);
	}
}

static const bv FULL = {255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0, 0, 0};

static inline bv soup(struct rng *r)
{
	bq q = {rnd(r), rnd(r)};
	return (bv)q & FULL;
}
