# XMASGO.COM - the last thing the boot disk (disk 2) starts.  It stays in memory, so the
# boot disk can come out: it asks for disk 1, runs XMAS.EXE from A: (or B: on a machine
# with two floppy drives), and asks again when the program ends.  Esc goes to DOS.
# Its own command tail is handed on to XMAS.EXE.  K runs KATMAI.EXE, the game on the boot disk itself.
# Built by tools/freedos/build.sh.
        .code16
        .intel_syntax noprefix
        .text
        .org 0x100
start:  mov sp, offset stk_top
        mov bx, offset stk_top + 15
        mov cl, 4
        shr bx, cl
        mov ah, 0x4a                    # give back all memory but our own
        int 0x21
        mov ax, 0x2524                  # critical errors (no disk in the drive): just fail
        mov dx, offset crit
        int 0x21
        mov [pb + 4], cs
        mov [pb + 8], cs
        mov [pb + 12], cs
        mov [pbk + 4], cs
        mov [pbk + 8], cs
        mov [pbk + 12], cs
        mov ax, 0x440e                  # does drive A: share its drive with another letter?
        mov bl, 1
        int 0x21
        jc ask
        test al, al                     # yes: one floppy drive, B: is the same one
        jnz ask
        mov byte ptr [two], 1
        mov dx, offset path_b           # two drives: disk 1 may already be in B:
        call run
        jnc ended
ask:    mov dx, offset m_ask
        call say
key:    mov ah, 8
        int 0x21
        cmp al, 27
        je quit
        cmp al, 0x6b                    # k or K: the game on this disk
        je kat
        cmp al, 0x4b
        je kat
        cmp al, 0
        jne go
        mov ah, 8                       # an extended key: eat its second byte
        int 0x21
go:     mov dx, offset path_a
        call run
        jnc ended
        cmp byte ptr [two], 0
        je none
        mov dx, offset path_b
        call run
        jnc ended
none:   mov dx, offset m_none
        call say
        jmp key
ended:  mov dx, offset m_end
        call say
        jmp key
kat:    mov dx, offset path_k
        mov bx, offset pbk
        call runb
        jnc ask
        mov dx, offset m_nok
        call say
        jmp key
quit:   mov dx, offset m_dos
        call say
        mov ax, 0x4c00
        int 0x21

run:    mov bx, offset pb               # exec the program at ds:dx; carry set if it could not start
runb:   push cs                         # the same with the parameter block at bx
        pop es
        mov cs:[save_sp], sp
        mov ax, 0x4b00
        int 0x21
        cli
        mov bx, cs
        mov ds, bx
        mov es, bx
        mov ss, bx
        mov sp, cs:[save_sp]
        sti
        cld
        ret
say:    mov ah, 9
        int 0x21
        ret
crit:   mov al, 3
        iret

two:    .byte 0
save_sp: .word 0
pb:     .word 0                         # environment: ours
        .word 0x80, 0                   # command tail: ours
        .word 0x5c, 0
        .word 0x6c, 0
pbk:    .word 0                         # for KATMAI.EXE: no command tail
        .word notail, 0
        .word 0x5c, 0
        .word 0x6c, 0
notail: .byte 0, 13
path_k: .asciz "A:\\KATMAI.EXE"
path_a: .asciz "A:\\XMAS.EXE"
path_b: .asciz "B:\\XMAS.EXE"
m_ask:  .ascii "\r\n  XMAS 2026\r\n\r\n  Take this boot disk out, put DISK 1 in drive A:\r\n  and press a key.   (Esc: the DOS prompt)\r\n\r\n  Or press K to play KATMAI, a game on this boot disk.\r\n$"
m_none: .ascii "\r\n  XMAS.EXE is not on that disk.  Put DISK 1 in and press a key.\r\n$"
m_end:  .ascii "\r\n  XMAS 2026 has ended.  Press a key to start it again,\r\n  or switch the computer off.   (Esc: the DOS prompt)\r\n$"
m_nok:  .ascii "\r\n  KATMAI.EXE is on the boot disk (disk 2).  Put it in and press K.\r\n$"
m_dos:  .ascii "\r\n  Put the boot disk (disk 2) back in for DOS commands.\r\n$"
        .balign 2
stk:    .space 256
stk_top:
