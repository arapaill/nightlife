/* Bit-banged SWD to the STM32U585. Same pins as Arduino's OpenOCD setup: SWDIO gpio25, SWCLK gpio26. */
#pragma once
#include "hw.h"
#define G(n) (0x00500000 + 0x1000 * (n))
#define OUT  (1 << 9 | 3 << 6) /* 8 mA, driven */

static void swd_dly(void)
{
	uint64_t e = ticks() + 6;
	while (ticks() < e)
		;
}

static void clk(int v)
{
	R32(G(26) + 4) = v << 1;
	(void)R32(G(26) + 4);
	swd_dly();
}

static void swd_bits(uint64_t v, int n)
{
	while (n--) {
		R32(G(25) + 4) = (v & 1) << 1;
		clk(0);
		clk(1);
		v >>= 1;
	}
}

static uint64_t swd_get(int n)
{
	uint64_t v = 0;
	for (int i = 0; i < n; i++) {
		clk(0);
		v |= (uint64_t)(R32(G(25) + 4) & 1) << i;
		clk(1);
	}
	return v;
}

static void dir(int out)
{
	R32(G(25)) = out ? OUT : 3;
	(void)R32(G(25));
}

static int swd_err;

static uint32_t swd_xfer(int ap, int rd, int addr, uint32_t w)
{
	for (int try = 0; try < 100; try++) {
		uint32_t q = ap | rd << 1 | (addr >> 2 & 3) << 2, v = 0;
		dir(1);
		swd_bits(1 | q << 1 | __builtin_parity(q) << 5 | 1 << 7, 8);
		dir(0);
		swd_get(1);
		int ack = swd_get(3), par = 0;
		if (ack == 1 && rd) {
			v = swd_get(32);
			par = swd_get(1);
		}
		swd_get(1);
		dir(1);
		if (ack == 1 && !rd) {
			swd_bits(w, 32);
			swd_bits(__builtin_parity(w), 1);
		}
		swd_bits(0, 8);
		if (ack == 1) {
			if (rd && par != __builtin_parity(v))
				swd_err |= 4;
			return v;
		}
		if (ack != 2) {
			swd_err |= ack == 4 ? 1 : 2;
			return 0;
		}
	}
	swd_err |= 8;
	return 0;
}

#define dp_w(a, v) swd_xfer(0, 0, a, v)
#define dp_r(a)	   swd_xfer(0, 1, a, 0)
#define ap_w(a, v) swd_xfer(1, 0, a, v)

static void mem_w(uint32_t a, uint32_t v)
{
	ap_w(4, a);
	ap_w(0xc, v);
}

static uint32_t mem_r(uint32_t a)
{
	ap_w(4, a);
	swd_xfer(1, 1, 0xc, 0);
	return dp_r(0xc);
}

static void mem_block(uint32_t a, const uint32_t *p, int words)
{
	for (int i = 0; i < words; i++) {
		if (!(i & 255))
			ap_w(4, a + 4 * i); /* TAR auto-increment wraps at 1 KB */
		ap_w(0xc, p[i]);
	}
	dp_r(0xc);
}

static void core_reg(int r, uint32_t v)
{
	mem_w(0xE000EDF8, v);
	mem_w(0xE000EDF4, 1 << 16 | r);
	for (int i = 0; i < 100 && !(mem_r(0xE000EDF0) & 1 << 16); i++)
		;
}

static uint32_t swd_connect(void)
{
	R32(G(26)) = OUT;
	dir(1);
	swd_bits(~0ull, 60);
	swd_bits(0xE79E, 16);
	swd_bits(~0ull, 60);
	swd_bits(0, 8);
	uint32_t id = dp_r(0);
	dp_w(0, 0x1e);
	dp_w(8, 0);
	dp_w(4, 0x50000000);
	for (int i = 0; i < 1000 && (dp_r(4) >> 28 & 0xa) != 0xa; i++)
		;
	return id;
}

extern const uint32_t mcu_bin[], mcu_end[];
#define FB 0x20010000u

/* Reset the MCU, load the program into its SRAM and start it. Returns 0 once it draws frames. */
static int mcu_boot(void)
{
	swd_err = 0;
	uint32_t id = swd_connect();
	printk("swd: DPIDR %x err %d\n", id, swd_err);
	if (swd_err || !id)
		return -1;
	uint32_t csw = swd_xfer(1, 1, 0, 0);
	csw = dp_r(0xc);
	ap_w(0, 0x4B000012); /* same protection bits as Arduino's config, words, auto-increment */
	printk("swd: CSW %x CPUID %x IDCODE %x\n", csw, mem_r(0xE000ED00), mem_r(0xE0044000));
	mem_w(0xE000EDF0, 0xA05F0003);
	mem_w(0xE000EDFC, 1); /* stop on the reset vector */
	mem_w(0xE000ED0C, 0x05FA0004);
	delay_us(20000);
	swd_err = 0;
	dp_w(0, 0x1e);
	uint32_t s = 0;
	for (int i = 0; i < 100 && !((s = mem_r(0xE000EDF0)) & 1 << 17); i++)
		delay_us(1000);
	if (!(s & 1 << 17)) {
		printk("swd: no halt, DHCSR %x err %d\n", s, swd_err);
		return -2;
	}
	int n = mcu_end - mcu_bin;
	mem_block(0x20000000, mcu_bin, n);
	for (int i = 0; i < n; i++)
		if (mem_r(0x20000000 + 4 * i) != mcu_bin[i]) {
			printk("swd: verify failed at word %d\n", i);
			return -3;
		}
	mem_w(FB, 0);
	mem_w(0xE000ED08, 0x20000000);
	core_reg(17, mcu_bin[0]);
	core_reg(13, mcu_bin[0]);
	core_reg(16, 1 << 24);
	core_reg(15, mcu_bin[1] & ~1u);
	mem_w(0xE000EDFC, 0);
	mem_w(0xE000EDF0, 0xA05F0000);
	delay_us(50000);
	uint32_t f0 = mem_r(FB + 4);
	delay_us(100000);
	uint32_t f1 = mem_r(FB + 4), mg = mem_r(FB);
	printk("mcu: %d bytes in SRAM, magic %x, %u frames/s, err %d\n", 4 * n, mg, (f1 - f0) * 10,
	       swd_err);
	return mg == 0x4c494645 && f1 != f0 && !swd_err ? 0 : -4;
}

static void show(const uint8_t px[104])
{
	mem_block(FB + 8, (const uint32_t *)px, 26);
}
