/* The innermost loop of KATMAI.EXE's picture, for the 386 and up: tiles into the line buffer.
   The same as the C in nes.c that stands beside its declaration (built without NES_ASM).

   void nes_tiles(const u8 *nt, const u16 *const *tp, unsigned fy, int first, int last)
   for i = first .. last - 1: the tile number is nt[i], its palette row nt[i + 0x1000] (NT_ROW);
   tp[number][fy] is its row of eight 2-bit pixels, which goes to nes_linepk[i]; the eight colour
   numbers go to nes_linebuf + 8 i, four at a time out of nes_pal4[row][four pixels]. */
        .text
        .globl _nes_tiles
        .p2align 4
_nes_tiles:
        pushl   %ebx
        pushl   %esi
        pushl   %edi
        pushl   %ebp
        movl    20(%esp), %esi                  /* nt */
        movl    24(%esp), %ebp                  /* tp */
        movl    28(%esp), %edi
        addl    %edi, %edi                      /* fy * 2 */
        movl    32(%esp), %ecx                  /* i */
        cmpl    36(%esp), %ecx
        jge     2f
        .p2align 4
1:      movzbl  (%esi,%ecx), %eax               /* the tile */
        movzbl  0x1000(%esi,%ecx), %edx         /* its palette row */
        movl    (%ebp,%eax,4), %eax
        shll    $10, %edx
        movzwl  (%eax,%edi), %eax               /* its pixels */
        movw    %ax, _nes_linepk(,%ecx,2)
        movl    %eax, %ebx
        shrl    $8, %ebx
        andl    $255, %eax
        movl    _nes_pal4(%edx,%ebx,4), %ebx
        movl    _nes_pal4(%edx,%eax,4), %eax
        movl    %ebx, _nes_linebuf(,%ecx,8)
        movl    %eax, _nes_linebuf+4(,%ecx,8)
        incl    %ecx
        cmpl    36(%esp), %ecx
        jl      1b
2:      popl    %ebp
        popl    %edi
        popl    %esi
        popl    %ebx
        ret
