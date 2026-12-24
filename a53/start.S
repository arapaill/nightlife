/* Entry from U-Boot bootm: EL1 or EL2, MMU off, position unknown. */
	.section .head, "ax"
	.globl _start
_start:	b	1f
	nop
	.quad	0x80000			/* text_offset */
	.quad	_bss_end - _start
	.quad	0xa			/* little endian, 4K pages, anywhere */
	.quad	0, 0, 0
	.ascii	"ARMd"
	.long	0
1:
#ifndef QEMU
	/* Watchdog first, 20 s: any hang below resets the board. */
	mov	x1, #0x7000
	movk	x1, #0x0f01, lsl #16
	str	wzr, [x1, #0x8]
	mov	w2, #1
	str	w2, [x1, #0x4]
	mov	w3, #(20 * 32768) & 0xffff
	movk	w3, #(20 * 32768) >> 16, lsl #16
	str	w3, [x1, #0x10]
	str	w3, [x1, #0x14]
	str	w2, [x1, #0x8]
	dsb	sy
#endif
	msr	daifset, #15
	adr	x4, _start
	ldr	x5, =_start		/* link address */
	ldr	x6, =_bss_end
	mov	x7, x5
2:	dc	ivac, x7
	add	x7, x7, #64
	cmp	x7, x6
	b.lo	2b
	dsb	sy
	ldr	x6, =_bss_start
3:	ldp	x8, x9, [x4], #16
	stp	x8, x9, [x5], #16
	cmp	x5, x6
	b.lo	3b
	ldr	x6, =_bss_end
4:	stp	xzr, xzr, [x5], #16
	cmp	x5, x6
	b.lo	4b
	dsb	sy
	ic	iallu
	dsb	sy
	isb
	mov	x19, #0
	ldr	x9, =common
	br	x9

	.globl	secondary
secondary:
	mov	x19, x0
common:	ic	iallu
	tlbi	vmalle1
	dsb	sy
	mov	x0, #3 << 20
	msr	cpacr_el1, x0
	ldr	x0, =0xff04
	msr	mair_el1, x0
	ldr	x0, =(32 | 1 << 8 | 1 << 10 | 3 << 12 | 1 << 23)
	msr	tcr_el1, x0
	adr	x0, l1
	msr	ttbr0_el1, x0
	ldr	x0, =vectors
	msr	vbar_el1, x0
	isb
	ldr	x0, =(0x30d00800 | 1 << 12 | 1 << 2 | 1)
	msr	sctlr_el1, x0
	isb
	ldr	x0, =stacks
	add	x1, x19, #1
	add	x0, x0, x1, lsl #16
	mov	sp, x0
	mov	x0, x19
	bl	cmain
5:	wfe
	b	5b

	.balign	4096
l1:	.quad	0x0060000000000401		/* 0-1 GB: device, no exec */
#ifdef QEMU
	.quad	0x0060000040000401
#else
	.quad	0				/* hypervisor and modem: unmapped, so never speculated into */
#endif
	.quad	0x0000000080000705		/* 2-3 GB: RAM, write-back, inner shareable */
	.quad	0
	.balign	2048
vectors:
	.rept	16
	mov	x0, sp
	mrs	x1, esr_el1
	mrs	x2, elr_el1
	mrs	x3, far_el1
	b	trap
	.balign	128
	.endr
	.globl	mcu_bin, mcu_end
	.balign	8
mcu_bin: .incbin "mcu.bin"
	.balign	4
mcu_end:
