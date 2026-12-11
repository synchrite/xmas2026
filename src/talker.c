/* Live text-to-speech through Creative's SBTALKER (First Byte SmoothTalker),
 * loaded with our XMASCAP.DRV output driver so the voice is captured into a
 * DOS buffer and mixed by our own engine instead of grabbing the Sound Blaster.
 *
 * SBTALKER interface (from READ.EXE): INT 2Fh AX=FBFBh -> AX=0, ES:BX = block;
 * far function at [block+4]; English text as a Pascal string at block+20h;
 * function AL=7 speaks it. XMASCAP.DRV appends every sample to the buffer
 * whose address we put in interrupt vector 6Eh (word count, then bytes). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <process.h>
#include <dpmi.h>
#include <go32.h>
#include <sys/farptr.h>
#include <sys/movedata.h>
#include "xmas.h"

#define TALK_RATE 8475          /* SmoothTalker output rate through the SB driver */

static int loaded = 0, ok = 0, buf_sel = 0, buf_seg = 0;
static unsigned short blk_seg, blk_off, fn_seg, fn_off;
static unsigned long old_6e;
static char dir[256];

int talker_available(void) { return ok; }

int talker_init(const char *exe_dir)
{
    char path[300], cwd[256];
    __dpmi_regs r;
    strcpy(dir, exe_dir);
    sprintf(path, "%sSBTALKER.EXE", exe_dir);
    if (access(path, R_OK) != 0) return 0;
    sprintf(cwd, "%sXMASCAP.DRV", exe_dir);
    if (access(cwd, R_OK) != 0) return 0;

    /* capture buffer in DOS memory, address published in vector 6Eh */
    buf_seg = __dpmi_allocate_dos_memory(4096, &buf_sel);       /* 64 KB */
    if (buf_seg < 0) return 0;
    _farpokew(_dos_ds, buf_seg * 16, 0);
    old_6e = _farpeekl(_dos_ds, 0x6E * 4);
    _farpokel(_dos_ds, 0x6E * 4, (unsigned long)buf_seg << 16);

    /* already resident? otherwise load it with our driver */
    memset(&r, 0, sizeof r); r.x.ax = 0xFBFB; __dpmi_int(0x2F, &r);
    if (r.x.ax != 0) {
        getcwd(cwd, sizeof cwd);
        if (exe_dir[0]) {
            char d[256]; strcpy(d, exe_dir);
            if (strlen(d) > 3 && (d[strlen(d) - 1] == '\\' || d[strlen(d) - 1] == '/')) d[strlen(d) - 1] = 0;
            chdir(d);
        }
        spawnl(P_WAIT, path, path, "/dXMASCAP", NULL);
        chdir(cwd);
        loaded = 1;
        memset(&r, 0, sizeof r); r.x.ax = 0xFBFB; __dpmi_int(0x2F, &r);
        if (r.x.ax != 0) return 0;
    }
    blk_seg = r.x.es; blk_off = r.x.bx;
    fn_off = _farpeekw(_dos_ds, blk_seg * 16 + blk_off + 4);
    fn_seg = _farpeekw(_dos_ds, blk_seg * 16 + blk_off + 6);
    ok = fn_seg != 0;
    return ok;
}

/* Speak one sentence (max 250 chars); returns 16-bit PCM at out_rate, length in *len */
short *talker_say(const char *text, int out_rate, int *len)
{
    unsigned char pas[256];
    __dpmi_regs r;
    int n, i, count, outn;
    unsigned char *raw;
    short *out;
    *len = 0;
    if (!ok) return NULL;
    n = (int)strlen(text);
    if (n > 250) n = 250;
    pas[0] = (unsigned char)n;
    memcpy(pas + 1, text, n);
    dosmemput(pas, n + 1, blk_seg * 16 + blk_off + 0x20);
    _farpokew(_dos_ds, buf_seg * 16, 0);
    memset(&r, 0, sizeof r);
    r.h.al = 7;
    r.x.cs = fn_seg; r.x.ip = fn_off;
    r.x.ds = blk_seg; r.x.es = blk_seg;
    __dpmi_simulate_real_mode_procedure_retf(&r);
    count = _farpeekw(_dos_ds, buf_seg * 16);
    if (count <= 0) return NULL;
    raw = malloc(count);
    dosmemget(buf_seg * 16 + 2, count, raw);
    outn = (int)((long long)count * out_rate / TALK_RATE);
    out = malloc(outn * sizeof(short));
    for (i = 0; i < outn; i++) {
        double p = (double)i * TALK_RATE / out_rate;
        int k = (int)p;
        double f = p - k;
        int a = raw[k < count ? k : count - 1], b = raw[k + 1 < count ? k + 1 : count - 1];
        out[i] = (short)(((a + (b - a) * f) - 128) * 200);
    }
    free(raw);
    *len = outn;
    return out;
}

void talker_shutdown(void)
{
    if (buf_seg > 0) {
        _farpokel(_dos_ds, 0x6E * 4, old_6e);
        __dpmi_free_dos_memory(buf_sel);
        buf_seg = 0;
    }
    if (loaded) {
        char p[300];
        sprintf(p, "%sREMOVE.EXE", dir);
        if (access(p, R_OK) == 0) spawnl(P_WAIT, p, p, NULL);
        loaded = 0;
    }
    ok = 0;
}
