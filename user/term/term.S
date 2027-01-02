.section .rodata
.global font8x16
font8x16:
    .incbin "drivers/fb/font8x16.bin"
.section .note.GNU-stack,"",@progbits
