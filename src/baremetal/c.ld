OUTPUT_FORMAT(binary)
OUTPUT_ARCH(i386:x86-64)

ENTRY(_start)

SECTIONS {
	. = 0xFFFF800000000000;

	.text : {
		* (.text)
	}

	. = ALIGN(16);

	.rodata : {
		* (.rodata)
	}

	. = ALIGN(16);

	.data : {
		* (.data)
	}

	. = ALIGN(16);

	__bss_start = .;
	.bss : {
		* (.bss)
	}
	__bss_stop = .;

	/DISCARD/ : {
		* (*)
	}
}
