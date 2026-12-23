    .section .crt0,"ax"
    .arm
    .global _start
_start:
    b       boot
    .space  156                 @ логотип: заполняется gbafix
    .ascii  "SKYBRIDGE\0\0\0"
    .ascii  "ASKE00"
    .byte   0x96,0,0
    .space  7
    .byte   0, 0                @ версия, контрольная сумма
    .space  2
boot:
    mov     r0, #0x12           @ стек IRQ
    msr     cpsr_c, r0
    ldr     sp, =0x03007FA0
    mov     r0, #0x1F           @ системный режим
    msr     cpsr_c, r0
    ldr     sp, =0x03007F00
    ldr     r0, =__data_load    @ копируем .data
    ldr     r1, =__data_start
    ldr     r2, =__data_end
1:  cmp     r1, r2
    ldrlo   r3, [r0], #4
    strlo   r3, [r1], #4
    blo     1b
    ldr     r1, =__bss_start    @ обнуляем .bss
    ldr     r2, =__bss_end
    mov     r3, #0
2:  cmp     r1, r2
    strlo   r3, [r1], #4
    blo     2b
    ldr     r0, =main
    bx      r0
    .pool
