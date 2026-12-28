/* Arm's MPS2 board with a Cortex-M33. It has more RAM; RAM_KB caps it. */
MEMORY
{
    FLASH (rx) : ORIGIN = 0x10000000, LENGTH = 4M
    RAM (rwx) : ORIGIN = 0x38000000, LENGTH = RAM_KB * 1K
}

HEAP_SIZE = 8K;
STACK_SIZE = 8K;
ENTRY(Reset_Handler)

SECTIONS
{
    .text :
    {
        KEEP(*(.vectors))
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
        __preinit_array_start = .;
        KEEP(*(.preinit_array*))
        __preinit_array_end = .;
        __init_array_start = .;
        KEEP(*(SORT(.init_array.*)))
        KEEP(*(.init_array))
        __init_array_end = .;
    } > FLASH
    .ARM.exidx : { *(.ARM.exidx* .ARM.extab*) } > FLASH

    .data :
    {
        . = ALIGN(4);
        __data_start = .;
        *(.data*)
        . = ALIGN(4);
        __data_end = .;
    } > RAM AT > FLASH
    __data_load = LOADADDR(.data);

    .bss (NOLOAD) :
    {
        . = ALIGN(4);
        __bss_start = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(8);
        __bss_end = .;
        end = .;
        . += HEAP_SIZE;
        /* The tensor arena gets all RAM that is left. */
        . = ALIGN(16);
        __arena_start = .;
    } > RAM
    __stack = ORIGIN(RAM) + LENGTH(RAM);
    __arena_end = ALIGN(__stack - STACK_SIZE - 15, 16);
    ASSERT(__arena_start < __arena_end, "no RAM left for the tensor arena")
}
