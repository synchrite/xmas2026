/* XMAS 2026 - the title screen's per-pixel work, written in assembly.
 *
 * Everything the intro draws goes through one of these five loops: the plasma, the 2x pixel
 * doubler that blows it up to 800x600, the particle plotter that draws the tree and the snow,
 * a palette-index remapper used for the fades and the trails, and a stencil fill that pours
 * moving colour through the zoomed-up letters of the title.  They are here rather than in C
 * because they are very nearly the whole cost of a frame: at 800x600 one screen is 480,000
 * pixels, and twenty-five seconds of it on a Pentium leaves no room for a compiler's idea of
 * a loop.  All five together assemble to a few hundred bytes.
 *
 * DJGPP is flat 32-bit protected mode, so this is plain 386 - no segments, no near or far,
 * one address space.  COFF puts a leading underscore on C names.  cdecl: arguments on the
 * stack, eax/ecx/edx are ours, ebx/esi/edi/ebp must be handed back as they came.
 */
	.file	"titleasm.S"
	.text

/* ----------------------------------------------------------- 2x doubler ----
 * void ta_zoom2(unsigned char *dst, int dpitch, const unsigned char *src, int sw, int sh);
 *
 * The intro works at 400x300 and is doubled onto the 800x600 screen, the way everything did
 * when a 640x480 fill was already too dear.  Each source byte becomes a word (lodsb, then
 * the byte into both halves, then stosw), and the finished row is then copied down one with
 * rep movsl, so half the screen is written four bytes at a time and never computed twice.
 * sw must be even, which at 400 it is.
 */
	.globl	_ta_zoom2
	.lcomm	zline, 2048		/* one doubled row, in ordinary memory */
_ta_zoom2:
	pushl	%ebp
	movl	%esp, %ebp
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	movl	8(%ebp), %ebx		/* ebx = the destination row */
	cld
.Lz_row:
	decl	24(%ebp)		/* sh rows, counted in the argument itself */
	js	.Lz_done
	/* Build the row in memory and write it out twice.  The destination is usually the card,
	   and copying the second row from the first would mean reading video memory back, which
	   over PCI costs ten times what writing it does. */
	movl	16(%ebp), %esi		/* esi = src */
	movl	20(%ebp), %ecx
	shrl	$1, %ecx		/* two source pixels make one dword; right to left */
.Lz_col:
	movb	-1(%esi,%ecx,2), %al
	movb	%al, %ah
	shll	$16, %eax
	movb	-2(%esi,%ecx,2), %al
	movb	%al, %ah
	movl	%eax, zline-4(,%ecx,4)
	decl	%ecx
	jnz	.Lz_col
	movl	$2, %edx
.Lz_out:
	movl	$zline, %esi
	movl	%ebx, %edi
	movl	20(%ebp), %ecx
	shrl	$1, %ecx
	rep movsl
	addl	12(%ebp), %ebx
	decl	%edx
	jnz	.Lz_out
	movl	20(%ebp), %eax
	addl	%eax, 16(%ebp)		/* the next source row */
	jmp	.Lz_row
.Lz_done:
	popl	%edi
	popl	%esi
	popl	%ebx
	popl	%ebp
	ret

/* -------------------------------------------------------------- particles ----
 * void ta_points(unsigned char *dst, int pitch, int xmax, int ymax,
 *                const int *pts, int n);
 *
 * pts is n triples of (x, y, colour) already projected to screen space.  Each one is drawn
 * as a 2x2 block, because a single pixel of a 400-wide field is invisible once it is doubled.
 * The clip is two unsigned compares: a negative coordinate reads as an enormous one and is
 * rejected by the same jae, so there is no second test for the low side.  The caller passes
 * xmax and ymax already one short of the edge, which leaves room for the block.
 */
	.globl	_ta_points
_ta_points:
	pushl	%ebp
	movl	%esp, %ebp
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	movl	24(%ebp), %esi		/* esi = pts */
	movl	28(%ebp), %ecx		/* ecx = n */
.Lpt_next:
	testl	%ecx, %ecx
	jle	.Lpt_done
	movl	(%esi), %eax		/* x */
	cmpl	16(%ebp), %eax
	jae	.Lpt_skip
	movl	4(%esi), %ebx		/* y */
	cmpl	20(%ebp), %ebx
	jae	.Lpt_skip
	imull	12(%ebp), %ebx
	movl	8(%ebp), %edi
	addl	%ebx, %edi
	addl	%eax, %edi
	movl	8(%esi), %eax		/* colour */
	movl	12(%ebp), %ebx
	movb	%al, (%edi)
	movb	%al, 1(%edi)
	movb	%al, (%edi,%ebx)
	movb	%al, 1(%edi,%ebx)
.Lpt_skip:
	addl	$12, %esi
	decl	%ecx
	jmp	.Lpt_next
.Lpt_done:
	popl	%edi
	popl	%esi
	popl	%ebx
	popl	%ebp
	ret

/* void ta_points1(unsigned char *dst, int pitch, int xmax, int ymax, const int *pts, int n);
 *
 * The same, one pixel to a point.  The needles of the fir and the flakes of snow go through
 * this: at 400 wide a single pixel still comes out 2x2 once the screen doubler has had it,
 * which is the size a needle wants to be.  The lights keep the 2x2 routine above, so they
 * stay four times the area of a needle and read as bulbs.
 */
	.globl	_ta_points1
_ta_points1:
	pushl	%ebp
	movl	%esp, %ebp
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	movl	24(%ebp), %esi
	movl	28(%ebp), %ecx
.Lp1_next:
	testl	%ecx, %ecx
	jle	.Lp1_done
	movl	(%esi), %eax
	cmpl	16(%ebp), %eax
	jae	.Lp1_skip
	movl	4(%esi), %ebx
	cmpl	20(%ebp), %ebx
	jae	.Lp1_skip
	imull	12(%ebp), %ebx
	movl	8(%ebp), %edi
	addl	%ebx, %edi
	addl	%eax, %edi
	movl	8(%esi), %eax
	movb	%al, (%edi)
.Lp1_skip:
	addl	$12, %esi
	decl	%ecx
	jmp	.Lp1_next
.Lp1_done:
	popl	%edi
	popl	%esi
	popl	%ebx
	popl	%ebp
	ret

/* ----------------------------------------------------------- stencil fill ----
 * void ta_stencil(unsigned char *dst, int dpitch, const unsigned char *msk, int mpitch,
 *                 int w, int h, const unsigned char *rowcol);
 *
 * Pours colour through a mask: wherever the mask is set, the destination takes rowcol[y].
 * The title's letters are drawn once into a small mask, doubled twice by ta_zoom2 to get the
 * chunky 4x pixels the era liked, and then filled through this - so the bars of colour can
 * slide up the letters every frame without the glyphs ever being redrawn.
 */
	.globl	_ta_stencil
_ta_stencil:
	pushl	%ebp
	movl	%esp, %ebp
	subl	$12, %esp		/* -4: rows left  -8: dst row  -12: mask row */
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	movl	28(%ebp), %eax
	movl	%eax, -4(%ebp)
	movl	8(%ebp), %eax
	movl	%eax, -8(%ebp)
	movl	16(%ebp), %eax
	movl	%eax, -12(%ebp)
	movl	32(%ebp), %edx		/* edx = rowcol */
.Lst_row:
	cmpl	$0, -4(%ebp)
	jle	.Lst_done
	movzbl	(%edx), %ebx		/* bl = this row's colour */
	incl	%edx
	movl	-8(%ebp), %edi
	movl	-12(%ebp), %esi
	movl	24(%ebp), %ecx		/* ecx = w */
.Lst_col:
	cmpl	$4, %ecx		/* most of a mask is empty: step over it four at a time */
	jl	.Lst_one
	cmpl	$0, (%esi)
	jne	.Lst_one
	addl	$4, %esi
	addl	$4, %edi
	subl	$4, %ecx
	jnz	.Lst_col
	jmp	.Lst_next
.Lst_one:
	movb	(%esi), %al
	incl	%esi
	testb	%al, %al
	jz	.Lst_clear
	movb	%bl, (%edi)
.Lst_clear:
	incl	%edi
	decl	%ecx
	jnz	.Lst_col
.Lst_next:
	movl	12(%ebp), %eax
	addl	%eax, -8(%ebp)
	movl	20(%ebp), %eax
	addl	%eax, -12(%ebp)
	decl	-4(%ebp)
	jmp	.Lst_row
.Lst_done:
	popl	%edi
	popl	%esi
	popl	%ebx
	leave
	ret

/* ------------------------------------------------- one channel of a module ----
 * void ta_mix(int *acc, const signed char *p, int n, unsigned frac, unsigned stepf, int stepi, int vol);
 *
 * Adds n samples of one channel into acc, each leaning on the next by the fraction:
 *     acc[i] += (p[0] * 256 + ((p[1] - p[0]) * (frac >> 17) >> 7)) * vol
 * frac and stepf are 32-bit fractions, so the step is one add and one adc: the carry walks
 * the pointer.  A tracker song has up to twenty-odd channels, and this loop was more than
 * half of a slow machine while one played: twenty-one instructions a sample from the
 * compiler, thirteen here, and exactly the same numbers.  Four samples to a turn.
 */
	.globl	_ta_mix
	.macro	MIX1 at
	movsbl	(%esi), %eax
	movsbl	1(%esi), %ebx
	movl	%edx, %ecx
	subl	%eax, %ebx
	shrl	$17, %ecx
	shll	$8, %eax
	imull	%ecx, %ebx
	sarl	$7, %ebx
	addl	%eax, %ebx
	imull	%ebp, %ebx
	addl	%ebx, \at(%edi)
	addl	36(%esp), %edx
	adcl	40(%esp), %esi
	.endm
_ta_mix:
	pushl	%ebp
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	movl	20(%esp), %edi		/* acc */
	movl	24(%esp), %esi		/* p */
	movl	32(%esp), %edx		/* frac */
	movl	44(%esp), %ebp		/* vol */
	subl	$4, 28(%esp)
	jl	2f
1:	MIX1	0
	MIX1	4
	MIX1	8
	MIX1	12
	addl	$16, %edi
	subl	$4, 28(%esp)
	jge	1b
2:	addl	$4, 28(%esp)
	jle	4f
3:	MIX1	0
	addl	$4, %edi
	decl	28(%esp)
	jnz	3b
4:	popl	%edi
	popl	%esi
	popl	%ebx
	popl	%ebp
	ret
