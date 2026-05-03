/* Provide constants that are needed in Constants.h */
TEXT_BASE = 0x00000000;

PROVIDE(FILESTORAGE_BASE = 0x01000000);
PROVIDE(FILESTORAGE_TOP = 0x07000000);
PROVIDE(STACK_TOP = 0x07FFFFFC);

PROVIDE(UART_BASE = 0x101F1000);  /* VersatilePB UART */

SECTIONS
{
    /* text section */
    . = TEXT_BASE;
    .text : {
        kernel/entry.o(.text)        /* Explicitly place entry.o's .text section first */
        *(.text*)               /* All other .text sections from other object files */
    	*(.gnu.linkonce.t.*)
    }

    . = ALIGN(4); 
    .rodata : {
        *(.rodata*)
    }

    . = ALIGN(4); 
    .data : {
        *(.data*)
    }

    . = ALIGN(4); 
    .bss : {
        _sbss = .;          /* Start of .bss section */
        *(.bss*)
        *(COMMON)
        _ebss = .;          /* End of .bss section */
    }
}