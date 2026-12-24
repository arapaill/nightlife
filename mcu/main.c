/* LED matrix driver for the STM32U585. Runs from SRAM: a power cycle brings the stock firmware back.
 * The A53 writes 104 brightness bytes into fb[] over SWD, this loop fades towards them. */
#include <stdint.h>
#define R(a)  (*(volatile uint32_t *)(a))
#define GPIOF 0x42021400u
extern uint32_t _stack;
void reset(void);

/* All pins off, so a crash never leaves one LED driven. */
static void fault(void)
{
	for (;;)
		R(GPIOF) &= 0xf0000000u;
}

__attribute__((section(".vec"), used)) void *const vec[16] = {
    &_stack, reset, fault, fault, fault, fault, fault, fault,
    0,	     0,	    0,	   fault, fault, 0,	fault, fault};

struct shared {
	uint32_t magic, frames;
	volatile uint8_t fb[104];
};

#define SH ((volatile struct shared *)0x20010000u)
static uint16_t cur[104];
static uint32_t set[104], mode[104];

static inline void wait(uint32_t n)
{
	if (n)
		__asm volatile("1: subs %0, #1\n bne 1b" : "+r"(n)::"cc");
}

void reset(void)
{
	R(0x46020C8C) |= 1 << 5;
	(void)R(0x46020C8C); /* GPIOF clock */
	R(0x46020C08) = (R(0x46020C08) & 0x0fffffff) | 1u << 28 |
			1 << 23; /* MSIS 24 MHz, the most range 4 allows */
	uint32_t keep = R(GPIOF) & 0xf0000000u, n = 0;
	R(GPIOF) = keep;
	for (int hi = 1; hi < 11; hi++) /* charlieplex pairs, order of Arduino's turnLed() */
		for (int lo = 0; lo < hi; lo++)
			for (int k = 0; k < 2 && n < 104; k++, n++) {
				int a = k ? hi : lo, b = k ? lo : hi;
				set[n] = 1u << a | 1u << (b + 16);
				mode[n] = keep | 1u << 2 * a | 1u << 2 * b;
			}
	for (int i = 0; i < 104; i++) {
		cur[i] = 0;
		SH->fb[i] = 0;
	}
	SH->frames = 0;
	SH->magic = 0x4c494645;
	for (;;) {
		for (int i = 0; i < 104; i++) {
			uint32_t v = cur[i] >> 8, on = v * v >> 10;
			if (v > 8 && !on)
				on = 1;
			if (on) {
				R(GPIOF + 0x18) = set[i];
				R(GPIOF) = mode[i];
				wait(on);
			}
			R(GPIOF) = keep;
			wait(64 - on);
			cur[i] += ((int)(SH->fb[i] << 8) - (int)cur[i]) / 48;
		}
		SH->frames++;
	}
}
