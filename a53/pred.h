/* Finds every predecessor of a board, one column at a time. Given columns a, b and the wanted
 * result t, C[] lists each c with rule(a, b, c) = t: about one per level, so the search stays narrow. */
#pragma once
#include "life.h"
static uint8_t *C;  /* 1 << 24 */
static uint16_t *S; /* (1 << 24) + 1 per (a,b,t): start inside the 256-entry block */

static inline uint8_t rule3(uint32_t a, uint32_t b, uint32_t c)
{
	uint32_t o = 0, k1 = 0, k2 = 0, k3 = 0; /* bit-sliced neighbour count */
#define UP(v) (((v) << 1 | (v) >> 7) & 255)
#define DN(v) (((v) >> 1 | (v) << 7) & 255)
	uint32_t n[8] = {a, UP(a), DN(a), UP(b), DN(b), c, UP(c), DN(c)};
	for (int i = 0; i < 8; i++) {
		uint32_t x = n[i], y = o & x, z = k1 & y;
		o ^= x;
		k1 ^= y;
		k3 |= k2 & z;
		k2 ^= z;
	}
	return (o | b) & k1 & ~k2 & ~k3;
}

static void pred_table(uint32_t a0, uint32_t a1)
{
	for (uint32_t a = a0; a < a1; a++)
		for (uint32_t b = 0; b < 256; b++) {
			uint8_t r[256];
			uint16_t n[257] = {0}, *st = S + ((a << 16) | (b << 8));
			uint8_t *o = C + ((a << 16) | (b << 8));
			for (int c = 0; c < 256; c++)
				n[(r[c] = rule3(a, b, c)) + 1]++;
			for (int t = 0; t < 256; t++) {
				n[t + 1] += n[t];
				st[t] = n[t];
			}
			for (int c = 0; c < 256; c++)
				o[n[r[c]]++] = c;
		}
}

static inline uint32_t from(uint32_t a, uint32_t b, uint32_t t, uint32_t *e)
{
	uint32_t i = (a << 16) | (b << 8) | t;
	*e = t == 255 ? 256 : S[i + 1];
	return S[i];
}

/* Calls f(ctx, board) per predecessor until f returns nonzero or *nodes runs out. Returns the count.
 * r picks the starting point, so a search that is cut short still samples fairly. */
static uint32_t preds(bv target, struct rng *r, uint64_t *nodes, int (*f)(void *, bv), void *ctx)
{
	uint8_t t[W], p[W];
	uint32_t found = 0, base = rnd(r) % W, x0 = rnd(r) & 0xffff;
	uint32_t i[W], e[W];
	for (int k = 0; k < W; k++)
		t[k] = target[(base + k) % W];
	for (uint32_t n = 0; n < 65536; n++) {
		uint32_t ab = n * 40503u + x0;
		p[0] = ab >> 8;
		p[1] = ab;
		int k = 1; /* choosing p[k+1] from p[k-1], p[k], t[k] */
		i[1] = from(p[0], p[1], t[1], &e[1]);
		while (k) {
			if (i[k] == e[k]) {
				k--;
				continue;
			}
			p[k + 1] = C[((uint32_t)p[k - 1] << 16) | (p[k] << 8) | i[k]++];
			if (!*nodes)
				return found;
			--*nodes;
			if (k + 1 < W - 1) {
				k++;
				i[k] = from(p[k - 1], p[k], t[k], &e[k]);
				continue;
			}
			if (rule3(p[W - 2], p[W - 1], p[0]) == t[W - 1] &&
			    rule3(p[W - 1], p[0], p[1]) == t[0]) {
				bv b = {0};
				for (int j = 0; j < W; j++)
					b[(base + j) % W] = p[j];
				found++;
				if (f(ctx, b))
					return found;
			}
		}
	}
	return found;
}
