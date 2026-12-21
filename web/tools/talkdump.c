/* TALKDUMP.EXE (DJGPP): has the real SBTALKER speak every line in TALKLIST.TXT (made by
   web/tools/talklist.js) and keeps exactly what it says -- the 8-bit samples XMASCAP.DRV
   captures, before src/talker.c's stretching and resampling, which the web build does itself.
   Writes TALK.BIN (the samples, one line after another) and TALK.IDX (offset, length, text).
   Run in DOSBox-X next to SBTALKER.EXE, XMASCAP.DRV and REMOVE.EXE: see web/README.md. */
#include "../../src/talker.c"

void sb_prefill(void) {}
void audio_stop_pcm(void) {}
void audio_play_pcm(const short *pcm, int len, float gain) { (void)pcm; (void)len; (void)gain; }

static unsigned char raw[65536];
static int say_raw_(const char *text)
{
    unsigned char pas[256];
    __dpmi_regs r;
    int n = (int)strlen(text), count;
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
    if (count > 0) dosmemget(buf_seg * 16 + 2, count, raw);
    return count;
}
static int say_raw(const char *text)
{
    int r;
    guard_on();
    if (setjmp(boom)) { guard_off(); return -1; }
    r = say_raw_(text);
    guard_off();
    return r;
}

int main(void)
{
    FILE *in = fopen("TALKLIST.TXT", "r"), *bin, *idx;
    char line[300];
    long off = 0;
    int n = 0, bad = 0;
    if (!in) { printf("no TALKLIST.TXT\n"); return 1; }
    if (!talker_init("")) { printf("SBTALKER did not load\n"); return 1; }
    bin = fopen("TALK.BIN", "wb"); idx = fopen("TALK.IDX", "wb");
    while (fgets(line, sizeof line, in)) {
        int len = (int)strlen(line), c;
        while (len && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = 0;
        if (!len) continue;
        c = say_raw(line);
        if (c <= 0) { bad++; printf("! %s\n", line); continue; }
        fwrite(raw, 1, c, bin);
        fprintf(idx, "%ld\t%d\t%s\n", off, c, line);
        off += c; n++;
        if (n % 25 == 0) { printf("%d lines, %ld bytes\n", n, off); fflush(idx); }
    }
    fclose(bin); fclose(idx); fclose(in);
    talker_shutdown();
    printf("done: %d lines, %ld bytes, %d failed\n", n, off, bad);
    return 0;
}
