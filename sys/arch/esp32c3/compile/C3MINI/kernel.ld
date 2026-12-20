/* ESP32-C3 kernel: text in SRAM1 through the I-bus, data in SRAM1 through the D-bus.
   Everything loaded stays below 0x3FCA0000: the 2nd-stage bootloader runs from 0x3FCCC710 (D view) upward,
   ROM data starts at 0x3FCDE710.  SRAM0 (0x4037C000-0x4037FFFF) is the instruction cache. */
MEMORY {
	IRAM   (rx)  : ORIGIN = 0x40380000, LENGTH = 0x14000	/* D alias 0x3FC80000-0x3FC94000 */
	DRAM   (rw)  : ORIGIN = 0x3FC94000, LENGTH = 0xC000
	U0AREA (rw)  : ORIGIN = 0x3FCA0000, LENGTH = 0xC00
	UAREA  (rw)  : ORIGIN = 0x3FCA0C00, LENGTH = 0xC00
	USERRAM (rwx): ORIGIN = 0x3FCA4000, LENGTH = 0x34000
}
__kernel_flash_start	= ORIGIN(IRAM);
__kernel_flash_end	= ORIGIN(IRAM) + LENGTH(IRAM);
__kernel_data_start	= ORIGIN(DRAM);
__kernel_data_end	= ORIGIN(UAREA) + LENGTH(UAREA);
__user_data_start	= ORIGIN(USERRAM);
__user_data_end		= ORIGIN(USERRAM) + LENGTH(USERRAM);
u0			= ORIGIN(U0AREA);
u			= ORIGIN(UAREA);
u_end			= ORIGIN(UAREA) + LENGTH(UAREA);
_estack			= ORIGIN(UAREA) + LENGTH(UAREA);
ENTRY(_start)
SECTIONS {
	.iram0.text : {
		KEEP(*(.vectors))
		*(.text.start)
		*(.text .text.*)
		. = ALIGN(4);
	} > IRAM
	.dram0.data : {
		*(.rodata .rodata.* .srodata .srodata.*)
		*(.data .data.* .sdata .sdata.*)
		. = ALIGN(4);
	} > DRAM
	.dram0.bss (NOLOAD) : {
		_sbss = .;
		*(.sbss .sbss.* .bss .bss.*)
		*(COMMON)
		. = ALIGN(4);
		_ebss = .;
	} > DRAM
	_sbss2 = ORIGIN(U0AREA);
	_ebss_all = ORIGIN(UAREA) + LENGTH(UAREA);
	/DISCARD/ : { *(.comment) *(.riscv.attributes) *(.note*) }
}
