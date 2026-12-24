/* selftest [seed]: fast rule against the slow one, and the predecessor solver against known parents. */
#include <stdio.h>
#include <stdlib.h>
#include "../a53/pred.h"

static bv want, known;
static long wrong, hits;

static int visit(void *ctx, bv parent)
{
	(void)ctx;
	wrong += !eq(naive_step(parent), want);
	hits += eq(parent, known);
	return 0;
}

int main(int argc, char **argv)
{
	struct rng r;
	long bad = 0, parents = 0, missed = 0;
	seed(&r, argc > 1 ? atoi(argv[1]) : 1);

	for (int i = 0; i < 200000; i++) {
		bv s = soup(&r);
		bad += !eq(step(s), naive_step(s));
	}
	printf("step: %ld wrong of 200000\n", bad);

	C = malloc(1 << 24);
	S = malloc(2 << 24);
	if (!C || !S)
		return 1;
	pred_table(0, 256);
	for (int i = 0; i < 60; i++) {
		uint64_t nodes = 20000000;
		known = soup(&r);
		want = naive_step(known);
		hits = 0;
		parents += preds(want, &r, &nodes, visit, 0);
		missed += nodes && hits != 1; /* only a complete search must find it */
	}
	printf("preds: %ld parents, %ld wrong, %ld known parents missed\n", parents, wrong, missed);
	return bad || wrong || missed;
}
