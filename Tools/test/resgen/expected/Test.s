// Made by resgen: 2 files as a ResourceFS block, and TestResources(), which
// returns its address.  Do not edit.

        .text
        .balign 4
        .global TestResources
        .type   TestResources, %function
TestResources:
        adrp    x0, TestResources_block
        add     x0, x0, :lo12:TestResources_block
        ret

        .section .rodata
        .balign 4
TestResources_block:

        // Test.Hello, from resgen/files/Hello
        .word   0x00000038                  // to the next
        .word   0xffffff00                  // load: its type, time 0
        .word   0x00000000                  // exec
        .word   0x00000013                  // length
        .word   0x00000003                  // attributes: WR/
        .asciz  "Test.Hello"
        .byte   0x00
        .word   0x00000017                  // length + 4
        .byte   0x48,0x65,0x6c,0x6c,0x6f,0x2c,0x20,0x52,0x65,0x73,0x6f,0x75,0x72,0x63,0x65,0x46
        .byte   0x53,0x2e,0x0a
        .byte   0x00

        // Test.Deeper.Three, from resgen/files/Three,ffd
        .word   0x00000030                  // to the next
        .word   0xfffffd00                  // load: its type, time 0
        .word   0x00000000                  // exec
        .word   0x00000003                  // length
        .word   0x00000003                  // attributes: WR/
        .asciz  "Test.Deeper.Three"
        .byte   0x00,0x00
        .word   0x00000007                  // length + 4
        .byte   0x01,0x02,0x03
        .byte   0x00

        .word   0x00000000                  // the end
