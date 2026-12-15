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

/* ---------------------------------------------------------------- plasma ----
 * void ta_plasma(unsigned char *dst, int w, int h,
 *                const unsigned char *cx, const unsigned char *cy,
 *                const unsigned char *map, const unsigned char *rowoff);
 *
 * rowoff[y] slides the column table sideways for that row.  That shear is what turns standing
 * bands into the hanging, waving curtains of an aurora, and it costs one byte load a row.  cx
 * must therefore be at least w + 256 long; a table of zeroes gives a field that does not wave.
 *
 * A separable plasma: cx[] carries a column's worth of phase, cy[] a row's worth.  Adding
 * two sines would read as a grid, so the sum is bent through map[], a 256-entry ramp the
 * caller rebuilds as the intro goes on - that non-linearity is what makes it roll and fold.
 * One add and one lookup per pixel, which is as cheap as plasma gets.  The add is 8-bit on
 * purpose: addb wraps at 256, so there is no mask to pay for, and the zero-extended load
 * means the sum is a ready-made table index.
 */
	.globl	_ta_plasma
_ta_plasma:
	pushl	%ebp
	movl	%esp, %ebp
	subl	$8, %esp		/* -4(%ebp): rows left   -8(%ebp): cy walker */
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	movl	8(%ebp), %edi		/* edi = dst, walked by stosb */
	movl	16(%ebp), %eax
	movl	%eax, -4(%ebp)
	movl	24(%ebp), %eax
	movl	%eax, -8(%ebp)
	movl	28(%ebp), %edx		/* edx = map, held for the whole run */
	cld
.Lpl_row:
	cmpl	$0, -4(%ebp)
	jle	.Lpl_done
	movl	-8(%ebp), %eax
	movzbl	(%eax), %ebx		/* bl = cy[y]: this row's phase */
	incl	%eax
	movl	%eax, -8(%ebp)
	movl	20(%ebp), %esi		/* esi = cx, restarted every row ... */
	movl	32(%ebp), %eax		/* ... slid sideways by this row's own offset */
	movzbl	(%eax), %eax
	addl	%eax, %esi
	incl	32(%ebp)
	movl	12(%ebp), %ecx		/* ecx = w */
.Lpl_col:
	movzbl	(%esi), %eax		/* eax = cx[x], 0..255 */
	incl	%esi
	addb	%bl, %al		/* wraps inside al; eax stays a valid index */
	movb	(%edx,%eax), %al
	stosb
	decl	%ecx
	jnz	.Lpl_col
	decl	-4(%ebp)
	jmp	.Lpl_row
.Lpl_done:
	popl	%edi
	popl	%esi
	popl	%ebx
	leave
	ret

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
_ta_zoom2:
	pushl	%ebp
	movl	%esp, %ebp
	subl	$8, %esp		/* -4: rows left   -8: parked src */
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	movl	8(%ebp), %ebx		/* ebx = start of the destination row pair */
	movl	16(%ebp), %esi		/* esi = src */
	movl	24(%ebp), %eax
	movl	%eax, -4(%ebp)
	cld
.Lz_row:
	cmpl	$0, -4(%ebp)
	jle	.Lz_done
	movl	%ebx, %edi
	movl	20(%ebp), %ecx		/* ecx = sw */
.Lz_col:
	lodsb
	movb	%al, %ah
	stosw
	decl	%ecx
	jnz	.Lz_col
	movl	%esi, -8(%ebp)		/* park the source; esi is wanted for the row copy */
	movl	%ebx, %esi
	movl	%ebx, %edi
	addl	12(%ebp), %edi		/* ... to the row below it */
	movl	20(%ebp), %ecx
	shrl	$1, %ecx		/* 2*sw bytes is sw/2 dwords */
	rep movsl
	movl	-8(%ebp), %esi
	movl	12(%ebp), %eax
	addl	%eax, %ebx
	addl	%eax, %ebx		/* down two rows */
	decl	-4(%ebp)
	jmp	.Lz_row
.Lz_done:
	popl	%edi
	popl	%esi
	popl	%ebx
	leave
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

/* ------------------------------------------------------------ index remap ----
 * void ta_map(unsigned char *buf, int n, const unsigned char *map);
 *
 * Pushes a whole buffer through a 256-byte table in place.  The intro fades with this rather
 * than with the DAC, because the DAC is shared with the room's own palette and because a
 * table lets different parts of the picture fade at different rates - the snow can hold on
 * while the plasma goes dark.  It is also how the trails are done: a map that walks every
 * index one step down its own ramp leaves a comet behind every particle.
 */
	.globl	_ta_map
_ta_map:
	pushl	%ebp
	movl	%esp, %ebp
	pushl	%ebx
	pushl	%esi
	pushl	%edi
	movl	8(%ebp), %edi
	movl	%edi, %esi		/* read and write the same bytes, in step */
	movl	12(%ebp), %ecx
	movl	16(%ebp), %edx
	cld
.Lm_next:
	testl	%ecx, %ecx
	jle	.Lm_done
	lodsb
	movzbl	%al, %eax
	movb	(%edx,%eax), %al
	stosb
	decl	%ecx
	jmp	.Lm_next
.Lm_done:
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
	movb	(%esi), %al
	incl	%esi
	testb	%al, %al
	jz	.Lst_clear
	movb	%bl, (%edi)
.Lst_clear:
	incl	%edi
	decl	%ecx
	jnz	.Lst_col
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
