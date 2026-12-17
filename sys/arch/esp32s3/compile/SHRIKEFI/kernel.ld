/* ESP32-S3 kernel: text in SRAM1 via I-bus, data in SRAM1 D-bus, u. areas in SRAM1 below the data.
   SRAM2 (0x3FCF0000-) is not used: the ESP-IDF 2nd-stage bootloader gives it to the data cache. */
MEMORY {
	IRAM   (rx)  : ORIGIN = 0x40378000, LENGTH = 0x18000	/* D alias 0x3FC88000-0x3FCA0000 */
	DRAM   (rw)  : ORIGIN = 0x3FCB0000, LENGTH = 0x10000
	USERRAM (rwx): ORIGIN = 0x3FCC0000, LENGTH = 0x30000
	SRAM2  (rw)  : ORIGIN = 0x3FCA0000, LENGTH = 0x10000 - 0x1800
	U0AREA (rw)  : ORIGIN = 0x3FCAE800, LENGTH = 0xC00
	UAREA  (rw)  : ORIGIN = 0x3FCAF400, LENGTH = 0xC00
}
__kernel_flash_start	= ORIGIN(IRAM);
__kernel_flash_end	= ORIGIN(IRAM) + LENGTH(IRAM);
__kernel_data_start	= ORIGIN(DRAM);
__kernel_data_end	= ORIGIN(SRAM2) + 0x10000;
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
		*(.literal .text .literal.* .text.*)
		. = ALIGN(4);
	} > IRAM
	.dram0.data : {
		*(.rodata .rodata.*)
		*(.data .data.*)
		. = ALIGN(4);
	} > DRAM
	.dram0.bss (NOLOAD) : {
		_sbss = .;
		*(.sbss .sbss.* .bss .bss.*)
		*(COMMON)
		. = ALIGN(4);
		_ebss = .;
	} > DRAM
	.sram2.bss (NOLOAD) : {
		_sbss2 = .;
		*(.bss2)
		. = ALIGN(4);
	} > SRAM2
	_ebss_all = ORIGIN(UAREA) + LENGTH(UAREA);
	/DISCARD/ : { *(.comment) *(.xt.*) *(.xtensa.info) *(.note*) }
}
