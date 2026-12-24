/* Hardware check: sensors, clock table, SWD, LEDs, then a deliberate watchdog reset. */
#include "swd.h"

void trap(uint64_t *sp, uint64_t esr, uint64_t elr, uint64_t far)
{
	printk("\nTRAP esr %X elr %X far %X\n", esr, elr, far);
	for (;;)
		;
}

void cmain(uint64_t core)
{
	t_boot = ticks();
	uint64_t el;
	__asm volatile("mrs %0, CurrentEL" : "=r"(el));
	printk("\n\n== NIGHTLIFE hello: EL%u, timer %u Hz\n", (uint32_t)el >> 2, (uint32_t)hz());
#ifndef QEMU
	no_dump();
	for (int i = 0; i < 10; i++)
		printk("temp%d %d ", i, temp_dC(i));
	printk("\nopp now %u:", R32(0x0f521920));
	for (int i = 0; i < 12; i++)
		printk(" %u", opp_mhz(i));
	printk("\n");
	int r = mcu_boot();
	printk("mcu_boot %d\n", r);
	if (!r) {
		static uint8_t px[104];
		for (int f = 0; f < 8 * 13 + 1; f++) {
			for (int i = 0; i < 104; i++)
				px[i] = i < f ? 200 : 0;
			show(px);
			delay_us(20000);
			wdt_feed();
		}
		for (int f = 0; f < 40; f++) {
			for (int i = 0; i < 104; i++)
				px[i] = ((i % 13 + i / 13 + f) & 7) * 32;
			show(px);
			delay_us(60000);
			wdt_feed();
		}
		printk("mcu: frames %u err %d\n", mem_r(FB + 4), swd_err);
	}
	printk("watchdog test: not feeding it now, expect a reset in 20 s\n");
	wdt_feed();
	for (int i = 1; i <= 28; i++) {
		delay_us(1000000);
		printk("%d ", i);
	}
	printk("\nno bite, using PSCI\n");
#endif
	psci(PSCI_RESET, 0, 0, 0);
	printk("PSCI reset returned\n");
}
