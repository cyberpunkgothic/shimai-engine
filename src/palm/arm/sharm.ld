/* sharm: one block from address 0, linked with --emit-relocs; tools/palm/blob_pack.py lists
   every absolute address in it, and the app adds the block's real address to each.
   Order: entry, code, read-only data, data, GOT, then bss (zeroed by the app).
   (As the SID player's sidcore.ld.) */
ENTRY(sharmEntry)
SECTIONS
{
	. = 0;
	.entry : { KEEP(*(.entry)) }
	.text : { *(.text .text.*) *(.glue_7 .glue_7t .vfp11_veneer .v4_bx) }
	.rodata : { *(.rodata .rodata.*) }
	.ARM.exidx : { *(.ARM.exidx*) }
	.init_array : {
		. = ALIGN(4);
		__init_array_start = .;
		KEEP(*(SORT(.init_array.*))) KEEP(*(.init_array))
		__init_array_end = .;
	}
	.data : { . = ALIGN(4); *(.data .data.*) }
	.got : { *(.got.plt) *(.got) }
	. = ALIGN(8);
	__image_end = .;
	.bss (NOLOAD) : { *(.bss .bss.*) *(COMMON) . = ALIGN(8); }
	__bss_end = .;
	/DISCARD/ : { *(.comment) *(.note*) *(.ARM.attributes) *(.interp) *(.dynsym) *(.dynstr) *(.hash) *(.gnu.hash) }
}
