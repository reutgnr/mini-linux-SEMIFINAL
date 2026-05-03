/* Provide constants that are needed in Constants.h */
TEXT_BASE = 0x00000000;

PROVIDE(FILESTORAGE_BASE = 0x01000000);
PROVIDE(FILESTORAGE_TOP = 0x07000000);
PROVIDE(STACK_TOP = 0x07FFFFFC);

PROVIDE(UART_BASE = 0x101F1000);  /* VersatilePB UART */

ENTRY(_start)

SECTIONS
{
    /* text section */
    . = TEXT_BASE;
    .text : {
        *(.text*)
    	*(.gnu.linkonce.t.*)
    	*(.glue_7) *(.glue_7t)
    	*(.vfp11_veneer)
    	*(.v4_bx)
    }

    .rodata : {
        *(.rodata*)
        *(.gnu.linkonce.r.*)
    }

    .data : {
        *(.data*)
    }

    .bss : {
        _sbss = .;          /* Start of .bss section */
        *(.bss*)
        *(COMMON)
        _ebss = .;          /* End of .bss section */
    }
}