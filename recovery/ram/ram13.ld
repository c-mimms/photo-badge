ENTRY(_start)
SECTIONS
{
	. = 0x130000;
	.text : { *(.text._start) *(.text*) *(.rodata*) }
	/DISCARD/ : { *(.comment) *(.note*) }
}
