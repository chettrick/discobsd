/*
 * User executables on the ESP32-C3.  User RAM is SRAM1 0x3FCA4000-0x3FCD8000
 * (data bus); the same RAM is seen by the instruction bus at +0x700000.
 * Text is linked at the instruction-bus address, everything else at the
 * data-bus address that follows it.  The kernel loads both segments
 * through the data bus (see exec_elf.c).
 */
OUTPUT_ARCH(riscv)
ENTRY(_start)
PHDRS {
	text PT_LOAD FLAGS(5);
	data PT_LOAD FLAGS(6);
}
SECTIONS
{
	. = 0x403A4000;
	.text : {
		*(.text.startup .text.startup.*)
		*(.text .text.* .gnu.linkonce.t.*)
		. = ALIGN(16);
	} :text
	_etext = .;
	etext = .;
	. = . - 0x700000;
	.rodata : {
		*(.rodata .rodata.* .srodata .srodata.* .gnu.linkonce.r.*)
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
	__global_pointer$ = 0;
	/DISCARD/ : { *(.comment) *(.riscv.attributes) *(.note*) *(.eh_frame*) }
}
