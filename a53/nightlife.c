/* Searches for the Game of Life start that lives longest on a 13x8 torus, the UNO Q's LED matrix.
 * Core 0 runs the console, display and checks. Cores 1-3 search. */
#include "swd.h"
#include "pred.h"
extern char heap[];
extern void secondary(void);

struct run {
	bv b;
	uint32_t total;	    /* generations before the final cycle */
	uint32_t back, gen; /* grown backwards by back generations, from generation gen */
	uint32_t core;
};

#define POOL 64
/* floor_mu is the shortest run in a full pool, 0 until then. */
static struct run pool[POOL];
static volatile uint32_t npool, floor_mu, lock, up, tables;
static volatile uint64_t soups[4], layers, parents;
static volatile uint32_t deepest;
static uint64_t base_seed;

static void take(void)
{
	while (__atomic_exchange_n(&lock, 1, __ATOMIC_ACQUIRE))
		while (lock)
			__asm volatile("yield");
}

static void drop(void)
{
	__atomic_store_n(&lock, 0, __ATOMIC_RELEASE);
}

void trap(uint64_t *sp, uint64_t esr, uint64_t elr, uint64_t far)
{
	uint64_t id;
	__asm volatile("mrs %0, mpidr_el1" : "=r"(id));
	printk("\nTRAP cpu%u esr %X elr %X far %X\n", (uint32_t)id & 3, esr, elr, far);
	for (;;)
		; /* the watchdog takes it from here */
}

/* Keep the best runs. Two entries that share a future are the same family: keep the longer one. */
static bv tail_of(bv b, uint32_t total)
{
	for (uint32_t i = 120; i < total; i++)
		b = step(b);
	return b;
}

static void offer(struct run *n)
{
	bv t = tail_of(n->b, n->total);
	int slot = -1;
	take();
	for (uint32_t i = 0; i < npool; i++)
		if (eq(tail_of(pool[i].b, pool[i].total), t)) {
			slot = pool[i].total < n->total ? (int)i : -2;
			break;
		}
	if (slot == -1) {
		if (npool < POOL)
			slot = npool++;
		else {
			slot = 0;
			for (int i = 1; i < POOL; i++)
				if (pool[i].total < pool[slot].total)
					slot = i;
			if (pool[slot].total >= n->total)
				slot = -2;
		}
	}
	if (slot >= 0)
		pool[slot] = *n;
	if (npool == POOL) {
		uint32_t m = ~0u;
		for (int i = 0; i < POOL; i++)
			if (pool[i].total < m)
				m = pool[i].total;
		floor_mu = m;
	}
	drop();
}

static void soup_batch(struct rng *r, int core)
{
	bv s[4];
	uint32_t a[4], mu;
	for (int k = 0; k < 4; k++)
		s[k] = soup(r);
	ages4(s, a);
	soups[core] += 4;
	for (int k = 0; k < 4; k++)
		if (a[k] > 200 && a[k] > floor_mu) {
			cycle(s[k], &mu);
			if (mu > floor_mu) {
				struct run n = {s[k], mu, 0, 0, core};
				offer(&n);
			}
		}
}

#define KEEP 4096
#define BEAM 48

struct layer {
	uint32_t n;
	uint64_t seen;
	bv b[KEEP];
};
static struct layer la, lb;
static struct rng br;

static int collect(void *c, bv b)
{
	struct layer *l = c;
	l->seen++;
	if (l->n < KEEP)
		l->b[l->n++] = b;
	else {
		uint64_t j = rnd(&br) % l->seen;
		if (j < KEEP)
			l->b[j] = b;
	}
	return 0;
}

/* Look for a longer past of e, from one of its first generations. Returns 1 if e got longer. */
static int grow(struct run *e, uint32_t g, uint32_t stop)
{
	bv x = e->b;
	for (uint32_t i = 0; i < g; i++)
		x = step(x);
	struct layer *cur = &la, *nxt = &lb;
	cur->n = 1;
	cur->b[0] = x;
	uint32_t left = e->total - g;
	for (uint32_t d = 1; cur->n; d++) {
		nxt->n = 0;
		nxt->seen = 0;
		for (uint32_t i = 0; i < BEAM && i < cur->n && (int)(ms() - stop) < 0; i++) {
			uint32_t j = i + rnd(&br) % (cur->n - i);
			bv t = cur->b[j];
			cur->b[j] = cur->b[i];
			uint64_t nodes = 2000000;
			preds(t, &br, &nodes, collect, nxt);
		}
		layers++;
		parents += nxt->seen;
		if (nxt->n) {
			if (d > deepest)
				deepest = d;
			if (left + d > e->total) {
				struct run n = {nxt->b[0], left + d, e->back + left + d - e->total,
						g, 3};
				offer(&n);
				*e = n;
				return 1;
			}
		}
		struct layer *t = cur;
		cur = nxt;
		nxt = t;
	}
	return 0;
}

static struct run champion(void)
{
	struct run e = {0};
	take();
	for (uint32_t i = 0; i < npool; i++)
		if (pool[i].total > e.total)
			e = pool[i];
	drop();
	return e;
}

static void worker(int core)
{
	struct rng r;
	seed(&r, base_seed ^ (uint64_t)core << 56);
	seed(&br, base_seed ^ 0xbacc);
	uint32_t done = 0;
	for (;;) {
		for (int i = 0; i < 4096; i++)
			soup_batch(&r, core);
		/* On a PC, growing backwards lost to random soups for equal CPU time: 20 s per champion. */
		if (core != 3 || ms() < 60000)
			continue;
		struct run e = champion();
		if (e.total <= done)
			continue;
		uint32_t stop = ms() + 20000;
		for (uint32_t g = 0; g < 24 && (int)(ms() - stop) < 0;)
			if (grow(&e, g, stop)) {
				g = 0;
				stop = ms() + 20000;
			} else
				g++;
		done = e.total;
	}
}

/* Second opinion on every record: naive rule, whole run, exact cycle. */
static int check(bv b, uint32_t total)
{
	uint32_t mu, lam = cycle(b, &mu);
	bv x = b, y;
	if (mu != total)
		return 0;
	for (uint32_t i = 0; i + 1 < total; i++)
		x = naive_step(x);
	y = x;
	for (uint32_t i = 0; i < lam; i++)
		y = naive_step(y);
	if (eq(x, y))
		return 0; /* last generation before the cycle must not repeat */
	x = naive_step(x);
	y = naive_step(y);
	return eq(x, y) ? (int)lam : 0;
}

static uint8_t px[104], old[104];
static int mcu_ok;

static void flush(void)
{
#ifndef QEMU
	if (mcu_ok) {
		swd_err = 0;
		show(px);
	}
#endif
}

static void draw(bv b)
{
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++) {
			int i = y * W + x;
			if (get(b, x, y)) {
				old[i] += old[i] < 20;
				px[i] = old[i] == 1 ? 255 : old[i] < 20 ? 170 - 5 * old[i] : 70;
			} else {
				old[i] = 0;
				px[i] = px[i] > 48 ? 48 : px[i] > 8 ? px[i] - 8 : 0;
			}
		}
	flush();
}

static void number(uint32_t v)
{
	static const uint16_t f[10] = {0x7b6f, 0x2c97, 0x73e7, 0x73cf, 0x5bc9,
				       0x79cf, 0x79ef, 0x7249, 0x7bef, 0x7bcf};
	for (int i = 0; i < 104; i++)
		px[i] = 0;
	for (int d = 2; d >= 0; d--, v /= 10)
		for (int k = 0; k < 15; k++)
			if (f[v % 10] >> (14 - k) & 1)
				px[(k / 3 + 1) * W + d * 4 + 1 + k % 3] = 200;
	flush();
}

static void board(bv b)
{
	for (int i = 0; i < W; i++) {
		putch("0123456789abcdef"[b[i] >> 4]);
		putch("0123456789abcdef"[b[i] & 15]);
	}
}

static void idle_for(uint32_t t)
{
	uint32_t e = ms() + t;
	while ((int)(ms() - e) < 0)
		__asm volatile("yield");
}

static void selftest(void)
{
	struct rng r;
	int bad = 0;
	seed(&r, base_seed ^ 77);
	for (int i = 0; i < 20000; i++) {
		bv s = soup(&r);
		bad += !eq(step(s), naive_step(s));
	}
	printk("selftest: %d wrong of 20000\n", bad);
}

static void helper(uint64_t core)
{
	__atomic_fetch_add(&up, 1, __ATOMIC_SEQ_CST);
	pred_table(core * 64, core * 64 + 64);
	__atomic_fetch_add(&tables, 1, __ATOMIC_SEQ_CST);
	while (tables < 4)
		__asm volatile("yield");
	worker(core);
}

static void start_helpers(void)
{
	for (uint64_t c = 1; c < 4; c++) {
		int e = psci(PSCI_CPU_ON, c, (uintptr_t)secondary, c);
		if (e)
			printk("cpu%u: PSCI %d\n", (uint32_t)c, e);
	}
	pred_table(0, 64);
	__atomic_fetch_add(&tables, 1, __ATOMIC_SEQ_CST);
	while (tables < 4 && ms() < 15000)
		;
	printk("%u of 4 tables ready at %u ms, %u helpers\n", tables, ms(), up);
}

static int opp_top, opp_now;

static void full_speed(void)
{
	while (opp_top < 11 && opp_mhz(opp_top + 1) > opp_mhz(opp_top))
		opp_top++;
	opp_now = opp_top;
	opp(opp_now);
	printk("opp %d = %u MHz\n", opp_now, opp_mhz(opp_now));
}

/* One step down above 70 C, one step up below 64 C. Returns the hotter CPU sensor. */
static int govern(void)
{
	int a = temp_dC(3), b = temp_dC(4), t = a > b ? a : b;
	if (t > 700 && opp_now)
		opp(--opp_now);
	else if (t < 640 && opp_now < opp_top)
		opp(++opp_now);
	return t;
}

static void hang(const char *why)
{
	printk("%s, leaving it to the watchdog\n", why);
	for (;;)
		;
}

static uint64_t total_soups(void)
{
	return soups[1] + soups[2] + soups[3];
}

static void status(int temp, uint32_t best)
{
	static uint64_t last_soups;
	static uint32_t last_ms;
	uint64_t n = total_soups();
	uint32_t now = ms();
	printk("STAT t=%u temp=%d mhz=%u soups=%l rate=%l/s pool=%u floor=%u best=%u "
	       "layers=%l parents=%l deepest=%u",
	       now / 1000, temp, opp_mhz(opp_now), n, (n - last_soups) * 1000 / (now - last_ms + 1),
	       npool, floor_mu, best, layers, parents, deepest);
#ifndef QEMU
	if (mcu_ok)
		printk(" mcu=%u swderr=%d", mem_r(FB + 4), swd_err);
#endif
	printk("\n");
	last_soups = n;
	last_ms = now;
}

static void every_second(int asked, uint32_t best)
{
	static uint32_t next, count, stall;
	static uint64_t seen;
	if ((int)(ms() - next) < 0) {
		if (asked)
			status(temp_dC(3), best);
		return;
	}
	next = ms() + 1000;
	int temp = govern();
	stall = total_soups() == seen ? stall + 1 : 0;
	seen = total_soups();
	if (stall > 30)
		hang("workers stalled");
	if (asked || count++ % 60 == 0)
		status(temp, best);
}

static void announce(struct run *r)
{
	int period = check(r->b, r->total);
	printk("REC t=%u total=%u back=%u gen=%u period=%d %s core=%u b=", ms() / 1000, r->total,
	       r->back, r->gen, period, period ? "verified" : "CHECK-FAILED", r->core);
	board(r->b);
	printk("\n");
	for (int f = 0; f < 6; f++) {
		for (int i = 0; i < CELLS; i++)
			px[i] = f & 1 ? 0 : 90;
		flush();
		idle_for(90);
	}
}

/* One frame: the record as a number for 2 s, then its whole run and 3 s of the final cycle. */
static void frame(const struct run *r, int restart)
{
	static uint32_t n;
	static bv cur;
	if (restart || n > 20 + r->total + 30)
		n = 0;
	if (n < 20) {
		number(r->total);
		cur = r->b;
	} else {
		draw(cur);
		cur = step(cur);
	}
	n++;
}

void cmain(uint64_t core)
{
	C = (uint8_t *)heap;
	S = (uint16_t *)(heap + (1 << 24));
	if (core)
		helper(core);

	t_boot = ticks();
	base_seed = ticks() * 0x9E3779B97F4A7C15ull;
	printk("\n\n== NIGHTLIFE 13x8 torus, seed %X\n", base_seed);
	selftest();
	start_helpers();
#ifndef QEMU
	no_dump();
	int err = mcu_boot();
	mcu_ok = !err;
	printk("mcu_boot %d\n", err);
#endif
	full_speed();

	struct run best = {0};
	for (;;) {
		wdt_feed();
		struct run r = champion();
		int better = r.total > best.total;
		if (better) {
			best = r;
			announce(&best);
		}
		int key = getch();
		if (key == 'R')
			psci(PSCI_RESET, 0, 0, 0);
		if (key == 'W')
			hang("watchdog test");
		every_second(key == 's', best.total);
		if (best.total)
			frame(&best, better);
		idle_for(100);
	}
}
