SECTIONS
{
	. = 0x192000;
	.text : { *(.text.entry) *(.text*) *(.rodata*) }
	.data : { *(.data*) *(.bss*) *(COMMON) }
	prog_end = .;
	/DISCARD/ : { *(.comment) *(.note*) }
}
