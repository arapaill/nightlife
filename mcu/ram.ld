MEMORY { RAM (rwx) : ORIGIN = 0x20000000, LENGTH = 32K }
_stack = 0x20008000;
SECTIONS {
	.text : { KEEP(*(.vec)) *(.text*) *(.rodata*) *(.data*) . = ALIGN(4); } > RAM
	.bss (NOLOAD) : { *(.bss*) } > RAM
}
