SECTIONS
{
    . = 0x192000;
    .text : {
        KEEP(*(.text.entry))
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
        init_array_start = .;
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
        KEEP(*(.init_array))
        init_array_end = .;
    }
    /* The last word keeps the zeroed variables inside the file, so the badge needs no start-up copy. */
    .data : ALIGN(4) {
        *(.data*)
        *(.sdata*)
        *(.sbss*)
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        LONG(0)
    }
    /DISCARD/ : { *(.comment*) *(.note*) }
}
