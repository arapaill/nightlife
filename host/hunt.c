/* hunt <seed> <unix end time> <out>: random soups until the end time, records checked with the slow rule.
 * <out>.hist counts the soups that lived n*25 generations or more, for n >= 12. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "../a53/life.h"

static int naive_ok(bv b, uint32_t mu, uint32_t lam)
{
	bv x = b, y;
	for (uint32_t i = 0; i + 1 < mu; i++)
		x = naive_step(x);
	y = x;
	for (uint32_t i = 0; i < lam; i++)
		y = naive_step(y);
	if (eq(x, y))
		return 0;
	return eq(naive_step(x), naive_step(y));
}

int main(int c, char **v)
{
	struct rng r;
	seed(&r, strtoull(v[1], 0, 0));
	long end = atol(v[2]);
	char hn[256];
	snprintf(hn, 256, "%s.hist", v[3]);
	FILE *o = fopen(v[3], "a");
	static uint64_t h[200];
	uint64_t n = 0;
	uint32_t best = 0;
	(void)c;
	for (;;) {
		for (int j = 0; j < 1 << 20; j++, n += 4) {
			bv s[4];
			uint32_t a[4], mu, lam;
			for (int k = 0; k < 4; k++)
				s[k] = soup(&r);
			ages4(s, a);
			for (int k = 0; k < 4; k++)
				if (a[k] >= 300) {
					lam = cycle(s[k], &mu);
					if (mu < 300)
						continue;
					h[mu / 25 < 199 ? mu / 25 : 199]++;
					if (mu > best) {
						best = mu;
						fprintf(
						    o, "%ld REC total=%u period=%u %s soups=%lu b=",
						    (long)time(0), mu, lam,
						    naive_ok(s[k], mu, lam) ? "verified"
									    : "CHECK-FAILED",
						    n);
						for (int i = 0; i < W; i++)
							fprintf(o, "%02x", s[k][i]);
						fputc('\n', o);
						fflush(o);
					}
				}
		}
		FILE *f = fopen(hn, "w");
		uint64_t t = 0;
		fprintf(f, "soups %lu\n", n);
		for (int i = 199; i >= 12; i--)
			if ((t += h[i]))
				fprintf(f, "%d %lu\n", i * 25, t);
		fclose(f);
		if (time(0) >= end)
			return 0;
	}
}
