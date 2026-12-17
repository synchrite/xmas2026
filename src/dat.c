/* XMAS.DAT loader: palette, lighting weights, images and hotspots. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "xmas.h"
#include "lzma.h"

unsigned char dat_palette[768];
unsigned char dat_lite[256][4];

static Asset *assets;
static int dat_ver = 1;
static int unpack(const unsigned char *in, unsigned comp, unsigned char *out, unsigned raw, int ver)
{
    (void)ver;          /* the top bits of the length say which literal setting packed it best; 0 is the usual 3 */
    return lzma_decode(in, comp & 0xFFFFFFF, out, raw, (int)(comp >> 28) ^ 3, 0, 0);
}
static int nassets;

/* Entries come in four shapes (see tools/build_assets.py):
 *   type 1                      a hotspot: no pixels at all
 *   type 2                      a group: one LZMA blob holding the pixels of the entries
 *                               that follow it, so that frames of one animation compress
 *                               against each other instead of each starting from nothing
 *   type 0, comp > 0            an image compressed on its own
 *   type 0, comp = 0, raw > 0   an image whose pixels are the next raw bytes of the
 *                               open group
 *   type 3                      an alias: the same pixels as the image entry `raw` places
 *                               earlier, for frames that are byte-for-byte identical
 * A group's buffer is never freed: the members point into it. */
typedef struct { unsigned char *buf, *at, *end; } Group;

static unsigned char *claim(Group *g, Asset *a, unsigned raw, const char *path)
{
    if (!g->buf || g->at + raw > g->end) fatal("%s: %s outside its group", path, a->name);
    { unsigned char *p = g->at; g->at += raw; return p; }
}

static unsigned rd16(const unsigned char *p) { return p[0] | (p[1] << 8); }
static unsigned rd32(const unsigned char *p) { return rd16(p) | ((unsigned)rd16(p + 2) << 16); }
static int rds16(const unsigned char *p) { return (short)rd16(p); }

/* sprite groups that must exist with uniform frame sizes */
static const struct { const char *prefix; int frames; } groups[] = {
    {NULL, 0}       /* the knobs and reel hubs are drawn in code (src/knob.c) */
};
static const char *required[] = {
    /* "rack" is no longer required: src/rack.c draws the unit now.  A name left in this list
       after its asset stops being built makes the program fatal() before it draws anything,
       which looks exactly like a silent no-op start. */
    "room", "logs", "deck", "c_arrow", "c_hand",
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
            sprintf(nm, "%s%d", groups[g].prefix, f);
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

/* extra data file (PC.DAT): its assets are appended; it shares the main palette */
int dat_load_extra(const char *path)
{
    FILE *fp = fopen(path, "rb");
    long size;
    unsigned char *buf, *p;
    int i, n, keep = 0;
    if (!fp) return 0;
    fseek(fp, 0, SEEK_END); size = ftell(fp); fseek(fp, 0, SEEK_SET);
    buf = malloc(size);
    if (!buf || fread(buf, 1, size, fp) != (size_t)size) { fclose(fp); free(buf); return 0; }
    fclose(fp);
    if (memcmp(buf, "XM26", 4)) { free(buf); return 0; }
    { int ver = rd16(buf + 4), nimg = 0; Group g; unsigned char **img;
    n = rd16(buf + 6);
    img = calloc(n, sizeof *img);
    if (!img) { free(buf); return 0; }          /* an optional file: go without it rather than die */
    g.buf = g.at = g.end = NULL;
    p = buf + 8 + 768 + 1024;
    { Asset *grown = realloc(assets, (nassets + n) * sizeof(Asset));
      if (!grown) { free(img); free(buf); return 0; }
      assets = grown; }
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
        if (type == 2) {
            g.buf = malloc(raw);
            if (!g.buf || unpack(p, comp, g.buf, raw, ver) != (int)raw) fatal("%s: corrupt group", path);
            g.at = g.buf; g.end = g.buf + raw;
            p += comp & 0xFFFFFFF;
        } else if (type == 0) {
            if (comp && !strncmp(a->name, "mod", 3) && a->name[3] >= '0' && a->name[3] <= '9') {
                a->packed = p; a->ncomp = comp; keep = 1;       /* sixty-odd songs: unpacking them all was most of the wait at start-up */
                p += comp & 0xFFFFFFF;
            } else if (comp) {
                a->pix = malloc(raw);
                if (!a->pix || unpack(p, comp, a->pix, raw, ver) != (int)raw) fatal("%s: corrupt %s", path, a->name);
                p += comp & 0xFFFFFFF;
            } else a->pix = claim(&g, a, raw, path);
            if (nimg < n) img[nimg++] = a->pix;
        } else if (type == 3) {
            a->pix = raw <= (unsigned)nimg ? img[nimg - raw] : NULL;
            if (nimg < n) img[nimg++] = a->pix;
        }
    }
    free(img);
    }
    nassets += n;
    if (!keep) free(buf);
    return 1;
}

unsigned char *dat_song(const Asset *a)
{
    static unsigned char *cur = NULL;
    static const unsigned char *whose = NULL;
    unsigned char *d;
    int raw;
    if (!a || !a->packed) return a ? a->pix : NULL;
    if (whose == a->packed) return cur;
    raw = a->w * a->h;
    d = malloc(raw);
    if (!d || unpack(a->packed, a->ncomp, d, raw, 3) != raw) { free(d); return NULL; }
    free(cur);              /* there is one module player, and the caller is about to open this in it */
    cur = d; whose = a->packed;
    return d;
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
    if (memcmp(buf, "XM26", 4) || rd16(buf + 4) < 1 || rd16(buf + 4) > 3) fatal("%s: bad header", path);
    dat_ver = rd16(buf + 4);
    nassets = rd16(buf + 6);
    memcpy(dat_palette, buf + 8, 768);
    memcpy(dat_lite, buf + 8 + 768, 1024);
    p = buf + 8 + 768 + 1024;
    assets = calloc(nassets, sizeof(Asset));
    if (!assets) fatal("out of memory: %s needs %ld KB for its %d entries",
                       path, (long)(nassets * sizeof(Asset)) / 1024, nassets);
    { Group g; int nimg = 0; unsigned char **img = calloc(nassets, sizeof *img);
    g.buf = g.at = g.end = NULL;
    if (!img) fatal("out of memory");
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
        if (type == 2) {
            g.buf = malloc(raw);
            if (!g.buf) fatal("out of memory for a group");
            if (unpack(p, comp, g.buf, raw, dat_ver) != (int)raw) fatal("%s: corrupt group", path);
            g.at = g.buf; g.end = g.buf + raw;
            p += comp & 0xFFFFFFF;
        } else if (type == 0) {
            if (comp) {
                if (raw != (unsigned)(a->w * a->h)) fatal("asset %s: size mismatch", a->name);
                a->pix = malloc(raw);
                if (!a->pix) fatal("out of memory for %s", a->name);
                if (unpack(p, comp, a->pix, raw, dat_ver) != (int)raw) fatal("asset %s: corrupt data", a->name);
                p += comp & 0xFFFFFFF;
            } else {
                if (raw != (unsigned)(a->w * a->h)) fatal("asset %s: size mismatch", a->name);
                a->pix = claim(&g, a, raw, path);
            }
            if (nimg < nassets) img[nimg++] = a->pix;
        } else if (type == 3) {
            if (raw < 1 || raw > (unsigned)nimg) fatal("asset %s: bad alias", a->name);
            a->pix = img[nimg - raw];
            if (nimg < nassets) img[nimg++] = a->pix;
        }
    }
    free(img);
    }
    free(buf);
    validate();
    return nassets;
}

const Asset *dat_find(const char *name)
{
    /* Some things are looked up by name every time they are drawn.  Remember where the last 64
       names were (or that they are not there) instead of comparing 300 strings each time. */
    static struct { char n[16]; short at; } seen[64];
    static int upto = -1;
    unsigned h = 5381;
    const char *c;
    int i;
    if (upto != nassets) { memset(seen, 0, sizeof seen); upto = nassets; }
    for (c = name; *c; c++) h = h * 33 + (unsigned char)*c;
    h = (h ^ (h >> 7)) & 63;
    if (name[0] && !strncmp(seen[h].n, name, 16)) return seen[h].at < 0 ? NULL : &assets[seen[h].at];
    for (i = 0; i < nassets; i++) if (!strcmp(assets[i].name, name)) break;
    if (c - name < 16) { strcpy(seen[h].n, name); seen[h].at = (short)(i < nassets ? i : -1); }
    return i < nassets ? &assets[i] : NULL;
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
