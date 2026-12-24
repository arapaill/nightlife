/* UNO Q (QRB2210) hardware: timer, firmware calls, serial port, watchdog, temperature, CPU clock. */
#pragma once
#include <stdint.h>
#include <stdarg.h>
#define R32(a) (*(volatile uint32_t *)(uintptr_t)(a))

static inline uint64_t ticks(void)
{
	uint64_t v;
	__asm volatile("isb\n mrs %0, cntvct_el0" : "=r"(v));
	return v;
}

static inline uint64_t hz(void)
{
	uint64_t v;
	__asm volatile("mrs %0, cntfrq_el0" : "=r"(v));
	return v;
}

static uint64_t t_boot;

static inline uint32_t ms(void)
{
	return (ticks() - t_boot) * 1000 / hz();
}

static inline void delay_us(uint32_t us)
{
	uint64_t e = ticks() + hz() * us / 1000000;
	while (ticks() < e)
		;
}

static inline uint64_t psci(uint64_t f, uint64_t a, uint64_t b, uint64_t c)
{
	register uint64_t x0 __asm("x0") = f, x1 __asm("x1") = a, x2 __asm("x2") = b,
			     x3 __asm("x3") = c;
#ifdef QEMU
	__asm volatile("hvc #0"
		       : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3)::"memory", "x4", "x5", "x6", "x7",
			 "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17");
#else
	__asm volatile("smc #0"
		       : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3)::"memory", "x4", "x5", "x6", "x7",
			 "x8", "x9", "x10", "x11", "x12", "x13", "x14", "x15", "x16", "x17");
#endif
	return x0;
}

/* Secure firmware call, returns its status, first result in *out. */
static int64_t scm(uint32_t id, uint64_t info, uint64_t a, uint64_t b, uint64_t *out)
{
#ifdef QEMU
	*out = 0;
	return 0;
#else
	register uint64_t x0 __asm("x0"), x1 __asm("x1"), x2 __asm("x2"), x3 __asm("x3"),
	    x4 __asm("x4") = 0, x5 __asm("x5") = 0, x6 __asm("x6") = 0, x7 __asm("x7") = 0;
	x0 = id;
	x1 = info;
	x2 = a;
	x3 = b;
	do
		__asm volatile("smc #0"
			       : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3), "+r"(x4), "+r"(x5),
				 "+r"(x6), "+r"(x7)::"memory", "x8", "x9", "x10", "x11", "x12",
				 "x13", "x14", "x15", "x16", "x17");
	while (x0 == 1); /* interrupted, resume */
	*out = x1;
	return x0;
#endif
}

/* Without both calls a watchdog reset waits for a USB memory dump until the next power cycle.
 * They match Linux's download_mode=off and qcom_scm_disable_sdi(). */
static void printk(const char *f, ...);

static void no_dump(void)
{
	uint64_t was = 0, now = 0, r = 0, x;
	int e = scm(0xC2000501, 1, 0x3d3000, 0, &was);
	if (!e) {
		scm(0xC2000502, 2, 0x3d3000, was & ~0x30ull, &x);
		e = scm(0xC2000501, 1, 0x3d3000, 0, &now);
	}
	int s = scm(0x42000109, 2, 1, 0, &r);
	printk("dump mode %x -> %x err %d, watchdog debug off: err %d result %d\n", (uint32_t)was,
	       (uint32_t)now, e, s, (int)r);
}

#define PSCI_CPU_ON 0xC4000003
#define PSCI_RESET  0x84000009

#ifdef QEMU
static void putch(char c)
{
	R32(0x09000000) = c;
}

static int getch(void)
{
	return R32(0x09000018) & 16 ? -1 : (int)(R32(0x09000000) & 255);
}

static void wdt_feed(void)
{
}

static int temp_dC(int s)
{
	return 450;
}

static void opp(int i)
{
}

static uint32_t opp_mhz(int i)
{
	return 0;
}
#else
#define U 0x04a90000 /* GENI UART, left configured by U-Boot */

static void putch(char c)
{
	uint64_t e = ticks() + hz() / 200;
	R32(U + 0x618) = R32(U + 0x610) & (1u << 0 | 1u << 30);
	R32(U + 0x80c) = 2;
	R32(U + 0x270) = 1;
	R32(U + 0x600) = 1u << 27;
	while (!(R32(U + 0x610) & 1u << 30) && ticks() < e)
		;
	R32(U + 0x700) = c;
	R32(U + 0x618) = 1u << 30;
	while (!(R32(U + 0x610) & 1) && ticks() < e)
		;
	R32(U + 0x618) = 1;
}

static int getch(void)
{
	static int armed;
	if (!armed) {
		R32(U + 0x630) = 1u << 27;
		armed = 1;
	}
	if (!(R32(U + 0x804) & 0x1ffffff))
		return -1;
	int c = R32(U + 0x780) & 255;
	R32(U + 0x648) = R32(U + 0x640);
	R32(U + 0x618) = R32(U + 0x610) & ~1u;
	armed = !!(R32(U + 0x40) & 1u << 12);
	return c;
}

static void wdt_feed(void)
{
	R32(0x0f017004) = 1;
}

static int temp_dC(int s) /* TSENS v2: signed tenths of a degree */
{
	uint32_t v = R32(0x044110a0 + 4 * s);
	return v & 1 << 21 ? (int)(v << 20) >> 20 : 9999; /* no reading counts as hot */
}

static uint32_t opp_mhz(int i)
{
	uint32_t v = R32(0x0f521110 + 32 * i);
	return v >> 30 ? (v & 255) * 19200 / 1000 : 0;
}

static void opp(int i)
{
	R32(0x0f521920) = i;
}
#endif

static void puts_(const char *s)
{
	for (; *s; s++) {
		if (*s == '\n')
			putch('\r');
		putch(*s);
	}
}

static void printk(const char *f, ...) /* %l: 64-bit unsigned, %X: 64-bit hex */
{
	va_list a;
	va_start(a, f);
	for (; *f; f++) {
		char b[24];
		int n = 23;
		uint64_t v;
		b[23] = 0;
		if (*f != '%') {
			if (*f == '\n')
				putch('\r');
			putch(*f);
			continue;
		}
		switch (*++f) {
		case 's':
			puts_(va_arg(a, const char *));
			continue;
		case 'd': {
			int d = va_arg(a, int);
			if (d < 0) {
				putch('-');
				d = -d;
			}
			v = d;
			break;
		}
		case 'l':
			v = va_arg(a, uint64_t);
			break;
		case 'X':
		case 'x': {
			int full = *f == 'X';
			v = full ? va_arg(a, uint64_t) : va_arg(a, uint32_t);
			do
				b[--n] = "0123456789abcdef"[v & 15];
			while ((v >>= 4) || (full && n > 7));
			puts_(b + n);
			continue;
		}
		default:
			v = va_arg(a, uint32_t);
		}
		do
			b[--n] = '0' + v % 10;
		while (v /= 10);
		puts_(b + n);
	}
	va_end(a);
}
