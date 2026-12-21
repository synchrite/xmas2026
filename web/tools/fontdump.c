/* Writes the VGA BIOS 8x16 and 8x8 fonts to FONTS.BIN (4096 + 2048 bytes), the same three
   calls platform.c's gfx_load_font makes, so the web build draws with the identical glyphs. */
#include <stdio.h>
#include <string.h>
#include <dpmi.h>
#include <sys/movedata.h>
int main(void)
{
    static unsigned char f16[4096], f8[2048];
    __dpmi_regs r; FILE *f;
    memset(&r, 0, sizeof r); r.x.ax = 0x1130; r.h.bh = 6; __dpmi_int(0x10, &r);
    dosmemget(r.x.es * 16 + r.x.bp, 4096, f16);
    memset(&r, 0, sizeof r); r.x.ax = 0x1130; r.h.bh = 3; __dpmi_int(0x10, &r);
    dosmemget(r.x.es * 16 + r.x.bp, 1024, f8);
    memset(&r, 0, sizeof r); r.x.ax = 0x1130; r.h.bh = 4; __dpmi_int(0x10, &r);
    dosmemget(r.x.es * 16 + r.x.bp, 1024, f8 + 1024);
    f = fopen("FONTS.BIN", "wb"); fwrite(f16, 1, 4096, f); fwrite(f8, 1, 2048, f); fclose(f);
    return 0;
}
