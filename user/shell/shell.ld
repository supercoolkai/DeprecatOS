ENTRY(_start)

SECTIONS
{
  . = 0x40000000;

  .text :
  {
    *(.text)
    *(.text.*)
  }

  .rodata :
  {
    *(.rodata)
    *(.rodata.*)
  }

  . = ALIGN(0x1000);

  .data :
  {
    . = ALIGN(4);
    *(.data)
    *(.data.*)
    . = ALIGN(4);
  }

  .bss :
  {
    *(.bss)
    *(.bss.*)
    *(COMMON)
  }

ASSERT(. <= 0x60000000, "shell.bin exceeds the 1 MiB user code region (256 pages before STACK_ADDR)")

/DISCARD/ : {
  *(.eh_frame)
  *(.note.*)
  *(.got*)
  *(.comment)}
}
