/* funnel <seed> <seconds>: for each soup that lives 450+ generations, print its board every 25
 * generations before the end, reduced over shifts and flips. Equal boards mean shared futures. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../a53/life.h"

static bv canon(bv b)
{
	bv best = b;
	int first = 1;
	for (int f = 0; f < 4; f++)
		for (int dx = 0; dx < W; dx++)
			for (int dy = 0; dy < H; dy++) {
				bv t = {0};
				for (int x = 0; x < W; x++) {
					uint8_t c = b[(f & 1) ? W - 1 - x : x];
					if (f & 2) {
						uint8_t r = 0;
						for (int i = 0; i < 8; i++)
							r |= ((c >> i) & 1) << (7 - i);
						c = r;
					}
					t[(x + dx) % W] = (uint8_t)(c << dy | c >> ((8 - dy) & 7));
				}
				if (first || memcmp(&t, &best, 16) < 0) {
					best = t;
					first = 0;
				}
			}
	return best;
}

int main(int c, char **v)
{
	(void)c;
	struct rng r;
	seed(&r, strtoull(v[1], 0, 0));
	long end = time(0) + atol(v[2]);
	while (time(0) < end)
		for (int j = 0; j < 1 << 16; j++) {
			bv s[4];
			uint32_t a[4], mu;
			for (int k = 0; k < 4; k++)
				s[k] = soup(&r);
			ages4(s, a);
			for (int k = 0; k < 4; k++)
				if (a[k] >= 450) {
					cycle(s[k], &mu);
					if (mu < 450)
						continue;
					printf("%u", mu);
					bv x = s[k];
					for (uint32_t g = 0; g < mu; g++, x = step(x))
						if ((mu - g) % 25 == 0 && mu - g <= 600) {
							bv q = canon(x);
							printf(" %u:", mu - g);
							for (int i = 0; i < W; i++)
								printf("%02x", q[i]);
						}
					putchar('\n');
				}
		}
}
