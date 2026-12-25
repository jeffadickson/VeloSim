ENTRY(_start)
SECTIONS {
  . = 0x80000000;
  .text : { *(.init) *(.text*) *(.rodata*) *(.srodata*) }
  .data : { *(.data*) *(.sdata*) }
  . = ALIGN(4); __bss_start = .;
  .bss : { *(.sbss*) *(.bss*) *(COMMON) }
  . = ALIGN(16); __bss_end = .;
  . = . + 16384; __stack = .;
}
