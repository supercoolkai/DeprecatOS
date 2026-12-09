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

/DISCARD/ : {
  *(.eh_frame)
  *(.note.*)
  *(.got*)
  *(.comment)}
}
