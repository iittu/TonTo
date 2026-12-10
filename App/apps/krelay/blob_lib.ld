/* a screen's code blob behind the helper library: the library first, the same in every screen */
ENTRY(blob_main)
SECTIONS
{
    . = BASE;
    .blob : {
        KEEP(blob_lib.o(.text* .rodata* .data* .bss* COMMON))
        . = ALIGN(4);
        __lib_end = .;
        KEEP(*(.text.entry)) *(.text*) *(.rodata*) *(.data*) *(.bss*) *(COMMON)
    }
    /DISCARD/ : { *(.ARM.*) *(.comment) *(.note*) }
}
