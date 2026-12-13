/* Leave room for vita-elf-create module info and import tables. */
SECTIONS { . = ALIGN(0x10000) + 0xF000; }
INSERT AFTER .eh_frame;
