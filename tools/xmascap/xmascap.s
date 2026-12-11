# XMASCAP.DRV - speech output driver for SBTALKER that captures samples instead
# of playing them. Same 5-entry far-call table as Creative's BLASTER.DRV:
#   +00 put sample (AL = unsigned 8-bit sample)   +05 init
#   +0A flush / wait                               +0F get buffer offset (DI)
#   +14 shutdown
# Samples are appended to the capture buffer whose far address XMAS.EXE stores
# in interrupt vector 6Eh (0000:01B8). Buffer layout: word count, then bytes.
        .code16
        .intel_syntax noprefix
        .text
        .globl _start
_start:
        jmp     put
        nop
        nop
        .org    5
        jmp     init
        nop
        nop
        .org    0x0A
        jmp     flush
        nop
        nop
        .org    0x0F
        jmp     getbuf
        nop
        nop
        .org    0x14
        jmp     done
        nop
        nop
        .org    0x20
put:
        push    ds
        push    bx
        push    si
        xor     bx, bx
        mov     ds, bx
        cmp     word ptr ds:[0x1BA], 0
        je      1f
        lds     bx, ds:[0x1B8]
        mov     si, [bx]
        cmp     si, 0xFFF0
        jae     1f
        mov     [bx+si+2], al
        inc     si
        mov     [bx], si
1:
        pop     si
        pop     bx
        pop     ds
        retf
init:
        xor     ax, ax
        retf
flush:
        xor     ax, ax
        retf
getbuf:
        mov     di, 0x40
        retf
done:
        retf
