/* XMAS.DAT loader: palette, lighting weights, images and hotspots. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "xmas.h"
#include "inflate.h"
#include "lzma.h"

unsigned char dat_palette[768];
unsigned char dat_lite[256][4];

static Asset *assets;
static int dat_ver = 1;
static int unpack(const unsigned char *in, unsigned comp, unsigned char *out, unsigned raw, int ver)
{
    return ver == 2 ? lzma_decode(in, comp, out, raw, 3, 0, 0) : inflate_raw(in, comp, out, raw);
}
static int nassets;

static unsigned rd16(const unsigned char *p) { return p[0] | (p[1] << 8); }
static unsigned rd32(const unsigned char *p) { return rd16(p) | ((unsigned)rd16(p + 2) << 16); }
static int rds16(const unsigned char *p) { return (short)rd16(p); }

/* sprite groups that must exist with uniform frame sizes */
static const struct { const char *prefix; int frames; } groups[] = {
    {"n_bass_", 16}, {"n_treble_", 16}, {"n_balance_", 16}, {"n_volume_", 16},
    {"r_", 8}, {"t_", 9}, {NULL, 0}
};
static const char *required[] = {
    "room", "logs", "deck", "rack", "c_arrow", "c_hand",
    "d_meters_off", "d_lamp_off", "d_dooropen", "d_lever_up", "d_lever_dn",
    "k_eject_up", "k_eject_dn", "k_stop_up", "k_stop_dn", "k_rew_up", "k_rew_dn",
    "k_play_up", "k_play_dn", "k_ffwd_up", "k_ffwd_dn", "k_pause_up", "k_pause_dn",
    "h_tv", "h_tvscreen", "h_deck", "h_rack", "h_fire", "h_window", "h_tree",
    "deckpanel", "rackpanel", NULL
};

static void validate(void)
{
    int i, g, f;
    char nm[24];
    for (i = 0; required[i]; i++) dat_get(required[i]);
    for (g = 0; groups[g].prefix; g++) {
        const Asset *first = NULL;
        for (f = 0; f < groups[g].frames; f++) {
            const Asset *a;
            if (!strcmp(groups[g].prefix, "r_") || !strcmp(groups[g].prefix, "t_"))
                sprintf(nm, "%s%d", groups[g].prefix, f);
            else
                sprintf(nm, "%s%02d", groups[g].prefix, f);
            a = dat_get(nm);
            if (!a->pix) fatal("asset %s is not an image", nm);
            if (a->px < 0 || a->py < 0 || a->px > a->w || a->py > a->h)
                fatal("asset %s pivot outside frame", nm);
            if (!first) first = a;
            else if (strcmp(groups[g].prefix, "t_") && (a->w != first->w || a->h != first->h))
                fatal("asset %s size %dx%d differs from %s", nm, a->w, a->h, first->name);
        }
    }
    for (f = 0; f < 10; f++) {
        const Asset *a, *b;
        sprintf(nm, "g_%d", f); a = dat_get(nm);
        sprintf(nm, "g_%dh", f); b = dat_get(nm);
        if (a->w != b->w || a->h != b->h) fatal("counter digit %d frames differ", f);
    }
    /* sprites drawn with transparency must keep index 0 for "clear" only */
    for (i = 0; i < nassets; i++) {
        const Asset *a = &assets[i];
        if (a->pix && (a->name[0] == 'c' && a->name[1] == '_')) {
            int k, n = a->w * a->h, any = 0;
            for (k = 0; k < n; k++) if (a->pix[k] == PAL_TRANSPARENT) { any = 1; break; }
            if (!any) fatal("cursor %s has no transparent pixels", a->name);
        }
    }
}

unsigned char dat_palette2[768];
int dat_has_window = 0;

/* extra data file (WINDOW.DAT): its assets are appended, its palette kept separately */
int dat_load_extra(const char *path)
{
    FILE *fp = fopen(path, "rb");
    long size;
    unsigned char *buf, *p;
    int i, n;
    if (!fp) return 0;
    fseek(fp, 0, SEEK_END); size = ftell(fp); fseek(fp, 0, SEEK_SET);
    buf = malloc(size);
    if (!buf || fread(buf, 1, size, fp) != (size_t)size) { fclose(fp); free(buf); return 0; }
    fclose(fp);
    if (memcmp(buf, "XM26", 4)) { free(buf); return 0; }
    { int ver = rd16(buf + 4); n = rd16(buf + 6);
    memcpy(dat_palette2, buf + 8, 768);
    p = buf + 8 + 768 + 1024;
    assets = realloc(assets, (nassets + n) * sizeof(Asset));
    for (i = 0; i < n; i++) {
        Asset *a = &assets[nassets + i];
        unsigned type, raw, comp;
        memset(a, 0, sizeof *a);
        memcpy(a->name, p, 15); a->name[15] = 0;
        type = rd16(p + 16);
        a->x = rds16(p + 18); a->y = rds16(p + 20); a->w = rd16(p + 22); a->h = rd16(p + 24);
        a->px = rds16(p + 26); a->py = rds16(p + 28);
        raw = rd32(p + 30); comp = rd32(p + 34);
        p += 38;
        if (type == 0) {
            a->pix = malloc(raw);
            if (!a->pix || unpack(p, comp, a->pix, raw, ver) != (int)raw) fatal("%s: corrupt %s", path, a->name);
            p += comp;
        }
    }
    }
    nassets += n;
    free(buf);
    dat_has_window = dat_find("wv_plate") != NULL;
    return 1;
}

int dat_load(const char *path)
{
    FILE *fp = fopen(path, "rb");
    long size;
    unsigned char *buf, *p;
    int i;
    if (!fp) fatal("cannot open %s", path);
    fseek(fp, 0, SEEK_END); size = ftell(fp); fseek(fp, 0, SEEK_SET);
    buf = malloc(size);
    if (!buf || fread(buf, 1, size, fp) != (size_t)size) fatal("cannot read %s", path);
    fclose(fp);
    if (memcmp(buf, "XM26", 4) || (rd16(buf + 4) != 1 && rd16(buf + 4) != 2)) fatal("%s: bad header", path);
    dat_ver = rd16(buf + 4);
    nassets = rd16(buf + 6);
    memcpy(dat_palette, buf + 8, 768);
    memcpy(dat_lite, buf + 8 + 768, 1024);
    p = buf + 8 + 768 + 1024;
    assets = calloc(nassets, sizeof(Asset));
    for (i = 0; i < nassets; i++) {
        Asset *a = &assets[i];
        unsigned type, raw, comp;
        memcpy(a->name, p, 15); a->name[15] = 0;
        type = rd16(p + 16);
        a->x = rds16(p + 18); a->y = rds16(p + 20);
        a->w = rd16(p + 22); a->h = rd16(p + 24);
        a->px = rds16(p + 26); a->py = rds16(p + 28);
        raw = rd32(p + 30); comp = rd32(p + 34);
        p += 38;
        if (type == 0) {
            if (raw != (unsigned)(a->w * a->h)) fatal("asset %s: size mismatch", a->name);
            a->pix = malloc(raw);
            if (!a->pix) fatal("out of memory for %s", a->name);
            if (unpack(p, comp, a->pix, raw, dat_ver) != (int)raw) fatal("asset %s: corrupt data", a->name);
            p += comp;
        }
    }
    free(buf);
    validate();
    return nassets;
}

const Asset *dat_find(const char *name)
{
    int i;
    for (i = 0; i < nassets; i++)
        if (!strcmp(assets[i].name, name)) return &assets[i];
    return NULL;
}

const Asset *dat_get(const char *name)
{
    const Asset *a = dat_find(name);
    if (!a) fatal("missing asset '%s'", name);
    return a;
}

Rect dat_hot(const char *name)
{
    const Asset *a = dat_get(name);
    Rect r; r.x = a->x; r.y = a->y; r.w = a->w; r.h = a->h;
    return r;
}

void fatal(const char *fmt, ...)
{
    va_list ap;
    kb_shutdown();
    vid_shutdown();
    sb_shutdown();
    talker_shutdown();
    va_start(ap, fmt);
    fprintf(stderr, "XMAS2026: ");
    vfprintf(stderr, fmt, ap);
    fprintf(stderr, "\n");
    va_end(ap);
    exit(1);
}
