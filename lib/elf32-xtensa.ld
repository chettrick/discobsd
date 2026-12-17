/*
 * User executables on the ESP32-S3.  User RAM is SRAM1 0x3FCC0000-0x3FCF0000
 * (data bus); the same RAM is seen by the instruction bus at +0x6F0000.
 * Text is linked at the instruction-bus address, everything else at the
 * data-bus address that follows it.  The kernel loads both segments
 * through the data bus (see exec_elf.c).
 */
OUTPUT_ARCH(xtensa)
ENTRY(_start)
PHDRS {
	text PT_LOAD FLAGS(5);
	data PT_LOAD FLAGS(6);
}
SECTIONS
{
	. = 0x403B0000;
	.text : {
		*(.literal .text .literal.* .text.* .gnu.linkonce.t.*)
		. = ALIGN(4);
	} :text
	_etext = .;
	etext = .;
	. = . - 0x6F0000;
	.rodata : {
		*(.rodata .rodata.* .gnu.linkonce.r.*)
		. = ALIGN(4);
	} :data
	.data : {
		*(.data .data.* .gnu.linkonce.d.*)
		*(.sdata .sdata.*)
		. = ALIGN(4);
	} :data
	_edata = .;
	edata = .;
	.bss : {
		__bss_start = .;
		*(.sbss .sbss.* .bss .bss.* .gnu.linkonce.b.*)
		*(COMMON)
		. = ALIGN(4);
	} :data
	_end = .;
	end = .;
	/DISCARD/ : { *(.comment) *(.xt.*) *(.xtensa.info) *(.note*) *(.eh_frame*) }
}
