SECTIONS {
	. = 0xA0000000;
	.text : { *(.head) *(.text*) *(.rodata*) *(.data*) . = ALIGN(64); }
	_bss_start = .;
	.bss (NOLOAD) : { *(.bss*) *(COMMON) . = ALIGN(64); }
	_bss_end = .;
	stacks = ALIGN(65536);
	heap = stacks + 0x40000;
	/DISCARD/ : { *(.comment) *(.note*) *(.eh_frame*) }
}
