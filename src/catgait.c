/* The cat, drawn by the program: her side-on walk, gallop, standing, rising and lying down, and her
   head-on and tail-on walks.  The side-on frames are drawn from her one painted standing step (cw_0).
   A jointed skeleton (assets/source/cat_code/gait/gait.py) puts her feet down where a real cat's go:
   planted paws never slide, and each cycle carries her a fixed distance (CG_WALK_PX, CG_RUN_PX).
   Her coat is her own painting: the trunk is carried by the pelvis, spine, thigh and upper arm and
   laid down again; the legs are strips wrapped round the bones, their fur read from the painted legs.
   This is a C copy of dress.py; the frames are made once, when the room is set up.  No floating
   point is needed by the caller. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "xmas.h"
#include "catgait.h"

#define SW 159          /* the painted frame */
#define SH 75
#define OX 30           /* where it sits on the canvas */
#define OY 16
#define CWD 214
#define CHT 96
#define GRD 73.0f
#define PI_ 3.14159265f
#define MAXQ 640
/* the part of the canvas kept: every pose of both gaits lies inside it */
#define CG_X0 18
#define CG_Y0 10
#define CG_W 186
#define CG_H 82
#define CG_N 16        /* frames in each set */

typedef struct { float x, y; } V2;
static const unsigned char *SRC;
static float RGB[SH * SW][3];
static unsigned char AL[SH * SW], TR[SH * SW];
static float NOI[64 * 128];
static unsigned char cols[256]; static int ncols;     /* the palette entries she is painted in */
static unsigned char lut[32 * 32 * 32];

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float ssf(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }
/* np.interp over (x, y) pairs */
static float ip(float x, const float *p, int n)
{
    int i;
    if (x <= p[0]) return p[1];
    for (i = 1; i < n; i++) if (x <= p[2 * i]) {
        float x0 = p[2 * i - 2], x1 = p[2 * i];
        return x1 > x0 ? p[2 * i - 1] + (p[2 * i + 1] - p[2 * i - 1]) * (x - x0) / (x1 - x0) : p[2 * i + 1];
    }
    return p[2 * n - 1];
}

/* ------------------------------------------------------------ skeleton ---- */
typedef struct { float p, v; } Key;
static float key(float ph, const Key *k, int n)
{
    int i, j, q;
    float p[4], v[4], t, m1, m2;
    ph -= floorf(ph);
    i = n - 1;
    for (j = 0; j < n; j++) if (k[j].p <= ph) i = j;
    if (k[i].p > ph) i -= n;
    for (q = 0; q < 4; q++) {
        int jj = i + q - 1, w = ((jj % n) + n) % n, wrap = (jj - w) / n;
        p[q] = k[w].p + wrap; v[q] = k[w].v;
    }
    t = (ph - p[1]) / (p[2] - p[1]);
    m1 = (v[2] - v[0]) / (p[2] - p[0]) * (p[2] - p[1]);
    m2 = (v[3] - v[1]) / (p[3] - p[1]) * (p[2] - p[1]);
    if ((v[2] - v[1]) * (v[1] - v[0]) <= 0) m1 = 0;
    if ((v[3] - v[2]) * (v[2] - v[1]) <= 0) m2 = 0;
    return (2 * t * t * t - 3 * t * t + 1) * v[1] + (t * t * t - 2 * t * t + t) * m1 + (-2 * t * t * t + 3 * t * t) * v[2] + (t * t * t - t * t) * m2;
}
static void ball(float ph, float duty, float fwd, float back, float lift, float peak, float *x, float *l)
{
    float A = fwd + back, t, m, u;
    ph -= floorf(ph);
    if (ph < duty) { *x = fwd - A * ph / duty; *l = 0; return; }
    t = (ph - duty) / (1 - duty); m = -A / duty * (1 - duty);
    *x = (2 * t * t * t - 3 * t * t + 1) * -back + (t * t * t - 2 * t * t + t) * m + (-2 * t * t * t + 3 * t * t) * fwd + (t * t * t - t * t) * m;
    u = powf(t, logf(0.5f) / logf(peak));
    *l = lift * powf(sinf(PI_ * u), 1.3f);
}
static void ik(V2 a, V2 c, float l1, float l2, float side, V2 *e, V2 *w)
{
    float dx = c.x - a.x, dy = c.y - a.y, r = sqrtf(dx * dx + dy * dy), r2 = r < (l1 + l2) * 0.995f ? r : (l1 + l2) * 0.995f;
    float k = acosf(clampf((l1 * l1 + r2 * r2 - l2 * l2) / (2 * l1 * r2), -1, 1)), th = atan2f(dy, dx) + side * k, fx, fy, fl;
    e->x = a.x + l1 * cosf(th); e->y = a.y + l1 * sinf(th);
    fx = c.x - e->x; fy = c.y - e->y; fl = sqrtf(fx * fx + fy * fy) + 1e-9f;
    w->x = e->x + fx / fl * l2; w->y = e->y + fy / fl * l2;
}
static V2 dirv(float deg) { V2 r; r.x = sinf(deg * PI_ / 180); r.y = -cosf(deg * PI_ / 180); return r; }

typedef struct { int run; float duty, dutyf, ph[4], hf, hb, ff, fb, hl, fl; const Key *mh, *mf, *th, *tf; int nmh, nmf, nth, ntf; } Gait;
static const Key W_MH[] = {{0,-42},{.3f,-34},{.5f,-18},{.64f,10},{.73f,26},{.85f,-10},{.95f,-40}};
static const Key W_MF[] = {{0,-12},{.3f,3},{.5f,17},{.64f,42},{.74f,80},{.85f,50},{.94f,-2}};
static const Key W_TH[] = {{0,8},{.06f,0},{.5f,0},{.6f,-16},{.66f,-42},{.75f,-58},{.9f,4}};
static const Key W_TF[] = {{0,8},{.06f,0},{.5f,0},{.6f,-18},{.66f,-55},{.75f,-92},{.87f,-40},{.95f,8}};
static const Key R_MH[] = {{0,-48},{.13f,-26},{.27f,34},{.38f,74},{.58f,66},{.8f,-18},{.93f,-52}};
static const Key R_MF[] = {{0,-20},{.12f,6},{.226f,46},{.38f,108},{.6f,95},{.8f,30},{.93f,-24}};
static const Key R_TH[] = {{0,10},{.05f,0},{.17f,0},{.24f,-22},{.3f,-58},{.42f,-95},{.7f,-40},{.9f,8}};
static const Key R_TF[] = {{0,10},{.05f,0},{.15f,0},{.2f,-22},{.26f,-62},{.4f,-125},{.65f,-95},{.88f,2}};
/* legs in the order near hind, near fore, far hind, far fore */
static const Gait WALK = {0, .64f, .64f, {0, .25f, .5f, .75f}, 26, 20, 22, 24, 6.5f, 9.5f, W_MH, W_MF, W_TH, W_TF, 7, 7, 7, 8};
static const Gait RUN = {1, .27f, .27f * 70 / 74, {0, .43f, .91f, .53f}, 34.5f, 39.5f, 39, 31, 19, 19, R_MH, R_MF, R_TH, R_TF, 7, 7, 8, 8};
enum { NH, NF, FH, FF };
typedef struct { V2 j[5]; float p; } Leg;
typedef struct { int run, still; float t, pel, arch, head, tl[5]; V2 hip, sh; Leg L[4]; } Pose;    /* still: a held pose, tail angles in tl */

static void pose(const Gait *g, float t, Pose *ps)
{
    int run = g->run, l;
#define CO(f, p) cosf(2 * PI_ * ((f) * t - (p)))
    ps->run = run; ps->t = t; ps->still = 0;
    if (!run) {
        float bob = 0.8f * CO(2, .12f);
        ps->hip.x = 47; ps->hip.y = 22.6f + bob; ps->sh.x = 112; ps->sh.y = 33.8f - bob * 0.6f;
        ps->arch = 0; ps->pel = 0.035f * CO(2, .62f); ps->head = 0.4f * CO(2, .3f);
    } else {
        float e = CO(1, .35f), rise = 1.8f * CO(2, .35f) - 1.2f;
        ps->hip.x = 47 - 4.5f * e; ps->hip.y = 24.5f - rise - 3.2f * CO(1, .55f);
        ps->sh.x = 112 + 5 * e; ps->sh.y = 36.f - rise + 3.0f * CO(1, .55f);
        ps->arch = 4.6f * e - 2.6f; ps->pel = 0.15f * e - 0.03f; ps->head = -2.6f * CO(1, .55f);
    }
    for (l = 0; l < 4; l++) {
        float p = t - g->ph[l], x, lf, m, toe, s;
        Leg *L = &ps->L[l];
        V2 a, foot, d, k, w;
        p -= floorf(p);
        if (l == NH || l == FH) {
            ball(p, g->duty, g->hf, g->hb, g->hl, .42f, &x, &lf);
            a = ps->hip; a.x += l == NH ? 0 : 1;
            foot.x = 49 + x; foot.y = GRD - 3 - lf;
            m = key(p, g->mh, g->nmh); toe = key(p, g->th, g->nth);
            s = sinf(-toe * PI_ / 180); if (s < 0) s = 0;
            if (foot.y > GRD - 2.2f - 6.5f * s) foot.y = GRD - 2.2f - 6.5f * s;
            d = dirv(m); w.x = foot.x + 18 * d.x; w.y = foot.y + 18 * d.y;
            ik(a, w, 20.5f, 22, -1, &k, &w);
            L->j[4].x = foot.x + 7.5f * cosf(toe * PI_ / 180); L->j[4].y = foot.y - 7.5f * sinf(toe * PI_ / 180);
        } else {
            ball(p, g->dutyf, g->ff, g->fb, g->fl, .45f, &x, &lf);
            a = ps->sh; a.x += x * (run ? .23f : .2f) + (l == NF ? 0 : 1);
            foot.x = 110 + x; foot.y = GRD - 2.6f - lf;
            m = key(p, g->mf, g->nmf); toe = key(p, g->tf, g->ntf);
            s = sinf(-toe * PI_ / 180); if (s < 0) s = 0;
            if (foot.y > GRD - 2.2f - 6 * s) foot.y = GRD - 2.2f - 6 * s;
            d = dirv(m); w.x = foot.x + 8.5f * d.x; w.y = foot.y + 8.5f * d.y;
            ik(a, w, 17, 20.5f, 1, &k, &w);
            L->j[4].x = foot.x + 7 * cosf(toe * PI_ / 180); L->j[4].y = foot.y - 7 * sinf(toe * PI_ / 180);
        }
        L->j[0] = a; L->j[1] = k; L->j[2] = w; L->j[3] = foot; L->p = p;
    }
#undef CO
}

/* ------------------------------------------------------------- curves ---- */
typedef struct { int n; V2 q[MAXQ]; float S[MAXQ]; V2 T[MAXQ]; } Curve;
/* a polyline with its corners rounded, sampled every half pixel, with the length along the bones */
static void curve(const V2 *pts, int np, int k, Curve *c)
{
    static V2 z[MAXQ], pad[MAXQ + 64];
    int i, j, it, n = 0;
    float s = 0;
    for (i = 0; i < np - 1; i++) {
        V2 a = pts[i], b = pts[i + 1];
        float L = sqrtf((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y));
        int m = (int)(L * 2); if (m < 2) m = 2;
        for (j = 0; j < m && n < MAXQ - 1; j++) {
            c->q[n].x = a.x + (b.x - a.x) * j / m; c->q[n].y = a.y + (b.y - a.y) * j / m; c->S[n] = s + L * j / m; n++;
        }
        s += L;
    }
    c->q[n] = pts[np - 1]; c->S[n] = s; n++; c->n = n;
    for (it = 0; it < 3; it++) {
        for (i = 0; i < n + 2 * k; i++) pad[i] = c->q[i < k ? 0 : i - k >= n ? n - 1 : i - k];
        for (i = 0; i < n; i++) {
            float sx = 0, sy = 0;
            for (j = 0; j <= 2 * k; j++) { sx += pad[i + j].x; sy += pad[i + j].y; }
            z[i].x = sx / (2 * k + 1); z[i].y = sy / (2 * k + 1);
        }
        for (i = 0; i < n; i++) {
            float e = (float)(i < n - 1 - i ? i : n - 1 - i) / k; if (e > 1) e = 1;
            c->q[i].x += (z[i].x - c->q[i].x) * e; c->q[i].y += (z[i].y - c->q[i].y) * e;
        }
    }
    for (i = 0; i < n; i++) {           /* np.gradient, normalised */
        float tx, ty, l;
        if (i == 0) { tx = c->q[1].x - c->q[0].x; ty = c->q[1].y - c->q[0].y; }
        else if (i == n - 1) { tx = c->q[i].x - c->q[i - 1].x; ty = c->q[i].y - c->q[i - 1].y; }
        else { tx = (c->q[i + 1].x - c->q[i - 1].x) / 2; ty = (c->q[i + 1].y - c->q[i - 1].y) / 2; }
        l = sqrtf(tx * tx + ty * ty) + 1e-9f; c->T[i].x = tx / l; c->T[i].y = ty / l;
    }
}
static float d2at(const Curve *c, int i, float x, float y) { float dx = x - c->q[i].x, dy = y - c->q[i].y; return dx * dx + dy * dy; }
/* float to whole number without the x87 rounding-mode switch a C cast costs: the magic number puts it in the
   mantissa, rounded to nearest.  ifl is floor (for |v| < 2^21), irn rounds. */
static int irn(float v) { union { float f; int i; } u; u.f = v + 12582912.0f; return u.i - 0x4B400000; }
static int ifl(float v) { int i = irn(v); return (float)i > v ? i - 1 : i; }
/* nearest point of the curve: a coarse look every 8th point and at the hint, then downhill to the closest */
static int nearest(const Curve *c, float x, float y, int hint)
{
    int i, b = hint >= 0 ? hint : 0;
    float bd = d2at(c, b, x, y), d;
    for (i = 0; i < c->n; i += 12) if ((d = d2at(c, i, x, y)) < bd) { bd = d; b = i; }
    while (b + 1 < c->n && (d = d2at(c, b + 1, x, y)) < bd) { bd = d; b++; }
    while (b > 0 && (d = d2at(c, b - 1, x, y)) < bd) { bd = d; b--; }
    return b;
}
static int climb(const Curve *c, float x, float y, int b)
{
    float bd = d2at(c, b, x, y), d;
    while (b + 1 < c->n && (d = d2at(c, b + 1, x, y)) < bd) { bd = d; b++; }
    while (b > 0 && (d = d2at(c, b - 1, x, y)) < bd) { bd = d; b--; }
    return b;
}
/* distance along the curve, across it (positive in front, or above), and squared distance */
static void project(const Curve *c, int i, float x, float y, float *s, float *d, float *r2)
{
    float dx = x - c->q[i].x, dy = y - c->q[i].y;
    *s = c->S[i]; *d = dx * c->T[i].y - dy * c->T[i].x; *r2 = dx * dx + dy * dy;
}
static int at_s(const Curve *R, float s)            /* the curve's point at distance s */
{
    int lo = 0, hi = R->n - 1;
    while (lo < hi) { int m = (lo + hi) / 2; if (R->S[m] < s) lo = m + 1; else hi = m; }
    return lo;
}

/* -------------------------------------------------------- leg fur ---- */
static Curve RF, RH;
static const float SFNF[] = {0,0, 17,17, 37.5f,30.5f, 46,38.5f, 52,46.8f};
static const float SHNH[] = {0,0, 20.5f,22.6f, 42.5f,41.8f};
static const float WF[] = {0,8, 10,8, 16,6, 22,4.6f, 30,3.9f, 38,3.8f, 42,3.4f, 47,2.5f};
static const float WB[] = {0,8, 10,8, 16,6, 22,4.6f, 30,3.6f, 38,3.8f, 42,3.2f, 47,2.5f};
static const float HF[] = {0,9, 10,11, 17,10.5f, 22,8.4f, 28,6.4f, 36,4.8f, 42,3.9f, 46,3.6f, 54,3.6f, 59,4.1f, 63,4.1f, 67,2.9f};
static const float HB[] = {0,10, 10,10, 18,9.5f, 25,8, 32,5.8f, 38,4.4f, 42.5f,4.2f, 46,3.5f, 55,3.1f, 60,2.9f, 67,2.4f};
static const float FFW[] = {0,8, 10,7.6f, 17,6.4f, 24,5.5f, 33,4.5f, 38,4.1f, 43,3.8f, 47,4.1f, 52,2.9f};
static const float FBW[] = {0,7, 8,6.4f, 15,5.6f, 18,5.2f, 26,4.5f, 34,3.9f, 38,3.9f, 43,3.2f, 47,2.9f, 52,2.4f};
static const float HW1[] = {0,9, 18,9, 24,6.5f, 42,4.5f}, HW2[] = {0,9, 18,9, 24,6, 42,4};
static const float S2H[] = {40,29, 42.5f,30.5f, 60.5f,38.5f, 67,46.5f}, TK[] = {0,.45f, 13,1};
#define NP(a) ((int)(sizeof a / sizeof a[0] / 2))
/* her own fur at point i of a painted limb, u of the way across it (-1 back, 1 front) */
static void fur(const Curve *R, int i, float u, float wf, float wb, float *out)
{
    static const float fs[] = {.92f, .8f, .65f, .5f, .35f, .2f, 0};
    int k;
    float d = u > 0 ? u * wf : u * wb;
    for (k = 0; k < 7; k++) {
        int x = ifl(R->q[i].x + d * fs[k] * R->T[i].y), y = ifl(R->q[i].y - d * fs[k] * R->T[i].x);
        if (x < 0) x = 0;
        if (x > SW - 1) x = SW - 1;
        if (y < 0) y = 0;
        if (y > SH - 1) y = SH - 1;
        if (AL[y * SW + x]) { memcpy(out, RGB[y * SW + x], 3 * sizeof(float)); return; }
    }
    out[0] = 90; out[1] = 44; out[2] = 28;
}
/* everything a leg needs at distance s down it, a quarter pixel apart: widths, and where its fur is painted */
#define NS 272
typedef struct { float f, b, tk, w1, w2, wf, wb; short i1, i2; } LegAt;
static LegAt HT[NS], FT[NS];
static void leg_tables(void)
{
    int k;
    for (k = 0; k < NS; k++) {
        float s = k * 0.25f, s2;
        LegAt *h = &HT[k], *f = &FT[k];
        h->f = ip(s, HF, NP(HF)); h->b = ip(s, HB, NP(HB)); h->tk = ip(s, TK, 2);
        h->w1 = ip(s, HW1, 4); h->w2 = ip(s, HW2, 4); h->i1 = (short)at_s(&RH, ip(s, SHNH, 3));
        s2 = ip(s, S2H, 4); h->i2 = (short)at_s(&RF, s2); h->wf = ip(s2, WF, NP(WF)); h->wb = ip(s2, WB, NP(WB));
        f->f = ip(s, FFW, NP(FFW)); f->b = ip(s, FBW, NP(FBW)); f->tk = h->tk;
        s2 = ip(s, SFNF, NP(SFNF)); f->i2 = (short)at_s(&RF, s2); f->wf = ip(s2, WF, NP(WF)); f->wb = ip(s2, WB, NP(WB));
    }
}

/* ------------------------------------------------------------ canvas ---- */
typedef struct { int x0, y0, x1, y1; } Box;        /* x1, y1 one past */
static float cv[CHT][CWD][3];
static unsigned char al[CHT][CWD], LEGS[CHT][CWD], trm[CHT][CWD], tmp[CHT][CWD], kk[CHT][CWD], dpc[CHT][CWD];
static short ui[CHT][CWD], vi[CHT][CWD];
static float lr[CHT][CWD][3];
static Box legbox, trbox;
static void grow(Box *b, int n)
{
    b->x0 -= n; b->y0 -= n; b->x1 += n; b->y1 += n;
    if (b->x0 < 0) b->x0 = 0;
    if (b->y0 < 0) b->y0 = 0;
    if (b->x1 > CWD) b->x1 = CWD;
    if (b->y1 > CHT) b->y1 = CHT;
}

/* coverage is tested at five points a pixel (corners and middle), its colour read once */
static const float SUBX[5] = {.25f, .75f, .25f, .75f, .5f}, SUBY[5] = {.25f, .25f, .75f, .75f, .5f};
static short spx0[CHT], spx1[CHT];
static void leg(const Leg *J, int hind, int far)
{
    static Curve q;
    const LegAt *TB = hind ? HT : FT;
    float sk, nom = hind ? 67.f : 52.f;
    int i, x, y, useT = far || !hind;
    Box b;
    curve(J->j, 5, 4, &q);
    sk = nom / q.S[q.n - 1] * 4;                    /* curve length -> table step */
    /* the rows and columns the leg can reach: round each point, as wide as the leg is there */
    for (y = 0; y < CHT; y++) { spx0[y] = CWD; spx1[y] = -1; }
    b.x0 = CWD; b.y0 = CHT; b.x1 = b.y1 = 0;
    for (i = 0; i < q.n; i++) {
        int k = irn(q.S[i] * sk), yy, y0, y1;
        const LegAt *T = &TB[k > NS - 1 ? NS - 1 : k];
        float w = (T->f > T->b ? T->f : T->b) * (useT ? T->tk : 1) + 1.5f, cx = q.q[i].x + OX, cy = q.q[i].y + OY;
        if (i == 0) w = 8.5f;
        y0 = ifl(cy - w); y1 = ifl(cy + w);
        if (y0 < 0) y0 = 0;
        if (y1 > CHT - 1) y1 = CHT - 1;
        for (yy = y0; yy <= y1; yy++) {
            float dy = yy + 0.5f - cy, e = w * w - dy * dy, dx;
            int xa, xb;
            if (e <= 0) continue;
            dx = sqrtf(e); xa = ifl(cx - dx); xb = ifl(cx + dx);
            if (xa < 0) xa = 0;
            if (xb > CWD - 1) xb = CWD - 1;
            if (xa < spx0[yy]) spx0[yy] = (short)xa;
            if (xb > spx1[yy]) spx1[yy] = (short)xb;
        }
    }
    for (y = 0; y < CHT; y++) if (spx1[y] >= spx0[y]) {
        if (spx0[y] < b.x0) b.x0 = spx0[y];
        if (spx1[y] + 1 > b.x1) b.x1 = spx1[y] + 1;
        if (y < b.y0) b.y0 = y;
        if (y + 1 > b.y1) b.y1 = y + 1;
    }
    if (b.x1 <= b.x0) b.x0 = b.x1 = b.y0 = b.y1 = 0;
    legbox = b;
    memset(kk, 0, sizeof kk);
    for (y = b.y0; y < b.y1; y++) {
        int hint = -1;
        for (x = spx0[y]; x <= spx1[y]; x++) {
            int a, an = 0, got = 0;
            float c[3], s, d, r2;
            float cx = x + 0.5f - OX, cy = y + 0.5f - OY, ex, ey, tx, ty, s0, LT = q.S[q.n - 1];
            /* the nearest point of the bones: a coarse look every third pixel, else on from the last */
            hint = (hint < 0 || (x - spx0[y]) % 3 == 0) ? nearest(&q, cx, cy, hint) : climb(&q, cx, cy, hint);
            ex = cx - q.q[hint].x; ey = cy - q.q[hint].y; tx = q.T[hint].x; ty = q.T[hint].y; s0 = q.S[hint];
            for (a = 4; a >= 0; a--) {     /* the middle first; the corners measured from it */
                float ox = SUBX[a] - 0.5f, oy = SUBY[a] - 0.5f, f, bk, u, ax = ex + ox, ay = ey + oy;
                int k, ins;
                const LegAt *T;
                s = s0 + ox * tx + oy * ty; if (s < 0) s = 0; if (s > LT) s = LT;
                d = ax * ty - ay * tx; r2 = ax * ax + ay * ay;
                s *= sk; k = irn(s); if (k > NS - 1) k = NS - 1; if (k < 0) k = 0;
                s *= 0.25f; T = &TB[k];
                f = T->f; bk = T->b; if (useT) { f *= T->tk; bk *= T->tk; }
                ins = (d > 0 ? d < f : -d < bk) && (s < nom * 0.999f || r2 < 4.0f) && (s > 0.01f || r2 < 64);
                if (!ins) { if (a == 4 && (d > 0 ? d > f + 0.75f : -d > bk + 0.75f)) break; continue; }   /* well outside */
                if (!far) {                 /* the top of the limb melts into the flank's own fur */
                    int px = x, py = y;
                    if (trm[py][px]) {
                        float s0 = (hind ? 15 : 14) + 5 * (NOI[(py % 64) * 128 + px % 128] - 0.5f);
                        float dp = dpc[py][px] + 3.5f * (NOI[((py * 3 + 7) % 64) * 128 + (px * 5) % 128] - 0.5f);
                        if (!(s > s0 && dp < (hind ? 6 : 5))) continue;
                    }
                }
                an++;
                if (!got) {                 /* the colour: the middle if it is in, else the first corner in */
                    float lit;
                    u = d > 0 ? d / f : d / bk;
                    lit = 1.02f + 0.10f * u - 0.10f * u * u - (hind ? 0.26f : 0.04f) * clampf((-u - 0.6f) / 0.4f, 0, 1);
                    if (hind) {
                        float kq = (s - 39) / 3 + (NOI[(((ifl(d + 0.5f) + 9) % 64 + 64) % 64) * 128 + (ifl(s + 0.5f) % 128)] - 0.5f);
                        if (kq > 0.5f) fur(&RF, T->i2, u, T->wf, T->wb, c);
                        else fur(&RH, T->i1, u, T->w1, T->w2, c);
                    } else fur(&RF, T->i2, u, T->wf, T->wb, c);
                    for (i = 0; i < 3; i++) { c[i] = clampf(c[i] * lit, 0, 255); if (far) c[i] = c[i] * (i == 0 ? .58f : i == 1 ? .53f : .50f) + (i == 0 ? 4 : i == 1 ? 1 : 2); }
                    got = 1;
                }
                if (a == 4 && (d > 0 ? d < f - 0.75f : -d < bk - 0.75f) && s > 1 && s < nom - 1 && (far || !trm[y][x])) { an = 5; break; }   /* deep inside */
            }
            if (an >= 3) { kk[y][x] = 1; for (i = 0; i < 3; i++) lr[y][x][i] = c[i]; }
        }
    }
}
/* r1: one pixel round k, r2: the next pixel out; inside box b only */
static unsigned char r1[CHT][CWD], r2[CHT][CWD];
static void rings(unsigned char k[CHT][CWD], Box b)
{
    int x, y;
    for (y = b.y0; y < b.y1; y++) { memset(r1[y] + b.x0, 0, b.x1 - b.x0); memset(r2[y] + b.x0, 0, b.x1 - b.x0); }
    for (y = b.y0; y < b.y1; y++) for (x = b.x0; x < b.x1; x++) if (!k[y][x])
        r1[y][x] = (y > 0 && k[y - 1][x]) || (y < CHT - 1 && k[y + 1][x]) || (x > 0 && k[y][x - 1]) || (x < CWD - 1 && k[y][x + 1]);
    for (y = b.y0; y < b.y1; y++) for (x = b.x0; x < b.x1; x++) if (!k[y][x] && !r1[y][x])
        r2[y][x] = (y > 0 && r1[y - 1][x]) || (y < CHT - 1 && r1[y + 1][x]) || (x > 0 && r1[y][x - 1]) || (x < CWD - 1 && r1[y][x + 1]);
}
static void shade(unsigned char k[CHT][CWD], Box b, float f)
{
    int x, y, i;
    rings(k, b);
    for (y = b.y0; y < b.y1; y++) for (x = b.x0; x < b.x1; x++) if (al[y][x] && (r1[y][x] || r2[y][x])) {
        float m = r1[y][x] ? f : (1 + f) / 2;
        for (i = 0; i < 3; i++) cv[y][x][i] *= m;
    }
}
static void over(int sh)
{
    int x, y, i;
    Box b = legbox;
    grow(&b, 2);
    if (sh) {
        shade(kk, b, 0.8f);
        for (y = b.y0; y < b.y1; y++) for (x = b.x0; x < b.x1; x++) if (r1[y][x] && LEGS[y][x]) for (i = 0; i < 3; i++) cv[y][x][i] *= 0.62f;
    }
    for (y = b.y0; y < b.y1; y++) for (x = b.x0; x < b.x1; x++) if (kk[y][x]) {
        LEGS[y][x] = 1; al[y][x] = 1; for (i = 0; i < 3; i++) cv[y][x][i] = lr[y][x][i];
    }
}

/* -------------------------------------------------------------- trunk ---- */
static float segd(float u, float v, float ax, float ay, float bx, float by)
{
    float dx = bx - ax, dy = by - ay, t = clampf(((u - ax) * dx + (v - ay) * dy) / (dx * dx + dy * dy), 0, 1);
    float ex = u - ax - t * dx, ey = v - ay - t * dy;
    return sqrtf(ex * ex + ey * ey);
}
static void sico(float a, float *s, float *c)         /* small angles: no library call */
{
    float a2 = a * a;
    *s = a * (1 - a2 / 6 * (1 - a2 / 20 * (1 - a2 / 42)));
    *c = 1 - a2 / 2 * (1 - a2 / 12 * (1 - a2 / 30 * (1 - a2 / 56)));
}
static float bend(const Leg *J, float rx, float ry)
{
    float a = atan2f(J->j[1].y - J->j[0].y, J->j[1].x - J->j[0].x) - atan2f(ry, rx);
    a = fmodf(a + PI_, 2 * PI_); if (a < 0) a += 2 * PI_;
    return a - PI_;
}
static float softf(float a, float m) { return m * tanhf(a / m); }
typedef struct { float dl, nfb, b0, b1, xb; } Carry;
static void carry_setup(const Pose *ps, Carry *c)
{
    float bh = bend(&ps->L[NH], 11.5f, 19.5f), d = ps->run ? .26f : .62f, p;
    c->dl = bh > 0 ? softf(bh, .62f) : softf(bh, 1.15f);
    if (c->dl > 0) c->dl = 0.45f * tanhf(c->dl / 0.45f) < c->dl ? 0.45f * tanhf(c->dl / 0.45f) : c->dl;
    c->nfb = softf(bend(&ps->L[NF], -10.5f, 14), .30f);
    p = ps->L[NF].p / d; c->b0 = sinf(PI_ * (p < 1 ? p : 1)); if (c->b0 < 0) c->b0 = 0;
    p = ps->L[FF].p / d; c->b1 = sinf(PI_ * (p < 1 ? p : 1)); if (c->b1 < 0) c->b1 = 0;
    c->xb = 103 - (ps->L[NF].j[3].x - 110) * 0.12f;
}
/* what never changes at a point of the painted body: how much each limb owns it, and its share of each bend */
typedef struct { float whn, whp, wf, pelw, tn, tp, f, hd, arch, blade; } Fix;
static Fix FX[SH + 6][SW + 6];
static void fix_setup(void)
{
    int x, y;
    for (y = 0; y <= SH + 5; y++) for (x = 0; x <= SW + 5; x++) {
        float u = (float)x, v = (float)y, sd = segd(u, v, 50, 31, 57, 45), vs = ssf((v - 15) / 22), s;
        Fix *F = &FX[y][x];
        F->whn = ssf(1 - (sd - 5) / (u > 54 ? 27 : 17)) * vs;
        F->whp = ssf(1 - (sd - 5) / (u > 54 ? 19 : 17)) * vs;
        F->wf = ssf(1 - (segd(u, v, 106, 37, 100, 46) - 3) / 17) * ssf((v - 18) / 22);
        F->pelw = 1 - ssf((u - 48) / 34);
        F->tn = 0.42f * clampf(v - 31, 0, 30) * ssf((58 - u) / 14);
        F->tp = 0.42f * clampf(v - 31, 0, 30) * expf(-((u - 74) / 13) * ((u - 74) / 13));
        F->f = ssf((u - 47) / 65); F->hd = ssf((u - 106) / 26);
        s = sinf(PI_ * clampf((u - 40) / 78, 0, 1)); F->arch = s * s;
        F->blade = clampf((24 - v) / 14, 0, 1);
    }
}
/* a point of the painted body -> where it is now, and how much it belongs to a limb */
static float bladeu[SW + 6];
static void carry_cols(const Carry *c)
{
    int x;
    for (x = 0; x <= SW + 5; x++) {
        float a = (x - c->xb) / 6, b = (x - c->xb - 5) / 5;
        bladeu[x] = (a * a < 30 ? 2.3f * c->b0 * expf(-a * a) : 0) + (b * b < 30 ? 1.2f * c->b1 * expf(-b * b) : 0);
    }
}
static void carry(const Pose *ps, const Carry *c, int ix, int iy, float *X, float *Y, float *W)
{
    const Fix *F = &FX[iy][ix];
    float u = (float)ix, v = (float)iy, dl = c->dl, wh = dl < 0 ? F->whn : F->whp, x, y, sn, cs, px, py;
    sico(wh * dl, &sn, &cs); px = u - 47; py = v - 24;
    x = 47 + px * cs - py * sn; y = 24 + px * sn + py * cs;
    sico(F->wf * c->nfb, &sn, &cs); px = u - 110; py = v - 33;
    x += 110 + px * cs - py * sn - u; y += 33 + px * sn + py * cs - v;
    sico(ps->pel * F->pelw, &sn, &cs); px = x - 47; py = y - 24;
    x = 47 + px * cs - py * sn; y = 24 + px * sn + py * cs;
    y -= F->tn * (dl < 0 ? -dl : 0) + F->tp * (dl > 0 ? dl : 0);
    {
        float x0 = ps->hip.x, x1 = ps->sh.x, dh = ps->hip.y - 24, ds = ps->sh.y - 35;
        *X = x < 47 ? x0 + x - 47 : x > 112 ? x1 + x - 112 : x0 + (x - 47) * (x1 - x0) / 65;
        *Y = y + dh + (ds - dh) * F->f + ps->arch * F->arch + F->hd * ((ps->run ? 5.f : 1.5f) + ps->head) - bladeu[ix] * F->blade;
        if (ps->still && *Y > GRD - 7) *Y = GRD - 7 + 7 * tanhf((*Y - (GRD - 7)) / 7);     /* lying: the belly flattens on the floor */
    }
    *W = wh > F->wf ? wh : F->wf;
}
#ifndef Q
#define Q 2
#endif
#define GS 4      /* the body's motion is worked out every GS pixels and filled in between */
/* where each corner of each painted pixel goes, in 1/65536 pixel, and how much a limb owns it (x 40, same units) */
#define GX ((SW + GS) / GS * GS)
#define GY ((SH + GS) / GS * GS)
static int gx[GY + 1][GX + 1], gy[GY + 1][GX + 1], gw[GY + 1][GX + 1], bz[CHT][CWD];
static void skin_place(const Pose *ps)
{
    Carry c;
    int x, y, a, b, fq[Q];
    carry_setup(ps, &c); carry_cols(&c);
    for (a = 0; a < Q; a++) fq[a] = (2 * a + 1) * 256 / (2 * Q);       /* sample spots, in 1/256 of a pixel */
    for (y = 0; y <= GY; y += GS) for (x = 0; x <= GX; x += GS) {
        float X, Y, W;
        carry(ps, &c, x, y, &X, &Y, &W);
        gx[y][x] = irn((X + OX) * 256) << 8; gy[y][x] = irn((Y + OY) * 256) << 8; gw[y][x] = irn(W * 40 * 256) << 8;     /* irn is good to 2^22 */
    }
    for (y = 0; y <= GY; y += GS) for (x = 0; x < GX; x += GS) {
        int k, a0 = gx[y][x], a1 = gx[y][x + GS], b0 = gy[y][x], b1 = gy[y][x + GS], c0 = gw[y][x], c1 = gw[y][x + GS];
        for (k = 1; k < GS; k++) { gx[y][x + k] = a0 + (a1 - a0) / GS * k; gy[y][x + k] = b0 + (b1 - b0) / GS * k; gw[y][x + k] = c0 + (c1 - c0) / GS * k; }
    }
    for (y = 0; y < GY; y += GS) for (x = 0; x <= GX; x++) {
        int k, a0 = gx[y][x], a1 = gx[y + GS][x], b0 = gy[y][x], b1 = gy[y + GS][x], c0 = gw[y][x], c1 = gw[y + GS][x];
        for (k = 1; k < GS; k++) { gx[y + k][x] = a0 + (a1 - a0) / GS * k; gy[y + k][x] = b0 + (b1 - b0) / GS * k; gw[y + k][x] = c0 + (c1 - c0) / GS * k; }
    }
    memset(trm, 0, sizeof trm);
    for (y = 0; y < CHT; y++) for (x = 0; x < CWD; x++) bz[y][x] = -0x7FFFFFFF;
    trbox.x0 = CWD; trbox.y0 = CHT; trbox.x1 = trbox.y1 = 0;
    for (y = 0; y < SH; y++) for (x = 0; x < SW; x++) if (TR[y * SW + x]) {
        int X0 = gx[y][x], Y0 = gy[y][x], W0 = gw[y][x];
        int ax = gx[y][x + 1] - X0, ay = gy[y][x + 1] - Y0, aw = gw[y][x + 1] - W0;      /* along a row */
        int bx = gx[y + 1][x] - X0, by = gy[y + 1][x] - Y0, bw = gw[y + 1][x] - W0;      /* down a column */
        int cx = gx[y + 1][x + 1] - X0 - ax - bx, cy = gy[y + 1][x + 1] - Y0 - ay - by, cw = gw[y + 1][x + 1] - W0 - aw - bw;
        for (b = 0; b < Q; b++) {
            int f = fq[b];
            int sx = X0 + ((ax >> 4) * f >> 4), sy = Y0 + ((ay >> 4) * f >> 4), sw = W0 + ((aw >> 4) * f >> 4);
            int tx = bx + ((cx >> 4) * f >> 4), ty = by + ((cy >> 4) * f >> 4), tw = bw + ((cw >> 4) * f >> 4);
            for (a = 0; a < Q; a++) {
                int g = fq[a], X = sx + ((tx >> 4) * g >> 4), Y = sy + ((ty >> 4) * g >> 4), W, px = X >> 16, py = Y >> 16, nx, ny, z;
                if (px < 0 || px >= CWD || py < 0 || py >= CHT) continue;
                W = sw + ((tw >> 4) * g >> 4);
                nx = ((X & 0xFFFF) - 0x8000) >> 1; ny = ((Y & 0xFFFF) - 0x8000) >> 1;       /* 1/32768 */
                z = W - ((nx * nx + ny * ny) >> 14);
                if (z >= bz[py][px]) {
                    bz[py][px] = z; ui[py][px] = (short)x; vi[py][px] = (short)y; trm[py][px] = 1;
                    if (px < trbox.x0) trbox.x0 = px;
                    if (px >= trbox.x1) trbox.x1 = px + 1;
                    if (py < trbox.y0) trbox.y0 = py;
                    if (py >= trbox.y1) trbox.y1 = py + 1;
                }
            }
        }
    }
}
static void skin_mend(void)
{
    int x, y, it;
    grow(&trbox, 3);
    {   Box b = trbox; if (b.x0 < 2) b.x0 = 2; if (b.y0 < 2) b.y0 = 2; if (b.x1 > CWD - 2) b.x1 = CWD - 2; if (b.y1 > CHT - 2) b.y1 = CHT - 2;
        for (it = 0; it < 2; it++) {    /* close small tears where the skin pulled apart, from the nearest neighbour */
            static const int dd[4][2] = {{0, 1}, {0, -1}, {1, 0}, {-1, 0}};
            int k;
            for (y = b.y0; y < b.y1; y++) memcpy(tmp[y] + b.x0, trm[y] + b.x0, b.x1 - b.x0);
            for (k = 0; k < 4; k++) {
                int dy = dd[k][0], dx = dd[k][1];
                for (y = b.y0; y < b.y1; y++) for (x = b.x0; x < b.x1; x++)
                    if (!tmp[y][x] && trm[y - dy][x - dx] && trm[y - 2 * dy][x - 2 * dx] && (trm[y + dy][x + dx] || trm[y + 2 * dy][x + 2 * dx])) {
                        ui[y][x] = ui[y - dy][x - dx]; vi[y][x] = vi[y - dy][x - dx]; tmp[y][x] = 2;
                    }
            }
            for (y = b.y0; y < b.y1; y++) for (x = b.x0; x < b.x1; x++) trm[y][x] = tmp[y][x] != 0;
        }
    }
    {   /* the belly's lower edge, with narrow notches bridged */
        int bot[CWD], top[CWD], want[CWD], i, j;
        for (x = 0; x < CWD; x++) {
            bot[x] = -1; top[x] = CHT;
            for (y = trbox.y0; y < trbox.y1; y++) if (trm[y][x]) { if (top[x] == CHT) top[x] = y; bot[x] = y; }
        }
        for (i = 0; i < CWD; i++) {
            int lm = -1, rm = -1;
            for (j = i - 5; j <= i; j++) if (j >= 0 && bot[j] > lm) lm = bot[j];
            for (j = i; j <= i + 5; j++) if (j < CWD && bot[j] > rm) rm = bot[j];
            want[i] = lm < rm ? lm : rm;
        }
        for (y = trbox.y0 > 0 ? trbox.y0 : 1; y < trbox.y1; y++) for (x = trbox.x0; x < trbox.x1; x++)
            if (!trm[y][x] && trm[y - 1][x] && y <= want[x] && y > top[x] && y - bot[x] <= 14) { ui[y][x] = ui[y - 1][x]; vi[y][x] = vi[y - 1][x]; trm[y][x] = 1; }
    }
    for (x = 0; x < CWD; x++) { int n = 0; for (y = CHT - 1; y >= 0; y--) { n += trm[y][x]; dpc[y][x] = (unsigned char)(n > 255 ? 255 : n); } }
}

/* --------------------------------------------------------------- tail ---- */
static Curve RQ;
static const V2 TREST[6] = {{36, 19}, {30, 23}, {24, 27}, {18, 30}, {11, 31.5f}, {1, 30.5f}};
static void tail(const Pose *ps)
{
    static Curve tq;
    static const float wv[5] = {4, 7, 11, 16, 21}, wa[5] = {150, 150, 158, 172, 186};
    V2 pts[6];
    Carry c;
    float W, tse, lox = 1e9f, loy = 1e9f, hix = -1e9f, hiy = -1e9f;
    int i, x, y;
    Box b;
    carry_setup(ps, &c); carry_cols(&c);
    {   float X0, Y0;                               /* the root is carried with the body */
        carry(ps, &c, 36, 19, &X0, &Y0, &W);
        pts[0].x = X0; pts[0].y = Y0;
    }
    for (i = 0; i < 5; i++) {
        float l = sqrtf((TREST[i + 1].x - TREST[i].x) * (TREST[i + 1].x - TREST[i].x) + (TREST[i + 1].y - TREST[i].y) * (TREST[i + 1].y - TREST[i].y)), an;
        if (ps->still) an = ps->tl[i];
        else if (ps->run) an = 183 - 3 * i + wv[i] * sinf(2 * PI_ * (ps->t - 0.02f - 0.11f * i));
        else an = wa[i] + (i + 1) * 3.2f * sinf(2 * PI_ * (ps->t - 0.10f * i));
        pts[i + 1].x = pts[i].x + l * cosf(an * PI_ / 180); pts[i + 1].y = pts[i].y + l * sinf(an * PI_ / 180);
    }
    curve(pts, 6, 3, &tq);
    tse = tq.S[tq.n - 1];
    for (i = 0; i < tq.n; i++) {
        if (tq.q[i].x < lox) lox = tq.q[i].x;
        if (tq.q[i].x > hix) hix = tq.q[i].x;
        if (tq.q[i].y < loy) loy = tq.q[i].y;
        if (tq.q[i].y > hiy) hiy = tq.q[i].y;
    }
    b.x0 = ifl(lox + OX); b.x1 = ifl(hix + OX) + 1; b.y0 = ifl(loy + OY); b.y1 = ifl(hiy + OY) + 1; grow(&b, 7);
    for (y = b.y0; y < b.y1; y++) {
        int hint = -1;
        for (x = b.x0; x < b.x1; x++) {
            float X = x + 0.5f - OX, Y = y + 0.5f - OY, s, d, r2, px, py, lim;
            int bi, pi, qi;
            if (X >= pts[0].x + 2) continue;
            hint = nearest(&tq, X, Y, hint);
            project(&tq, hint, X, Y, &s, &d, &r2);
            if (d >= 7 || d <= -7 || r2 >= 49) continue;
            bi = at_s(&RQ, s);
            px = RQ.q[bi].x + d * RQ.T[bi].y; py = RQ.q[bi].y - d * RQ.T[bi].x;
            pi = ifl(px); qi = ifl(py);
            if (pi < 0) pi = 0;
            if (pi > SW - 1) pi = SW - 1;
            if (qi < 0) qi = 0;
            if (qi > SH - 1) qi = SH - 1;
            lim = 4.6f * sqrtf(clampf((tse - s) / 4, 0, 1)) + (s < tse - 0.2f ? 0.4f : 0) + (s < tse - 6 ? 3 : 0);
            if (!AL[qi * SW + pi] || pi >= 37 || d >= lim || -d >= lim) continue;
            memcpy(cv[y][x], RGB[qi * SW + pi], 3 * sizeof(float)); al[y][x] = 1;
        }
    }
}

/* -------------------------------------------------------- still poses ---- */
/* Held poses on the same skeleton (poses.py): standing, the sphinx she lies in, and the waking stretch
   (rump up, front legs long on the floor).  Steps between them are straight blends of these numbers. */
typedef struct { float hx, hy, sx, sy, arch, pel, head, lg[4][4], tl[5]; } Spec;     /* legs NH NF FH FF: foot x, lift, angle, toe */
#define NSPEC ((int)(sizeof(Spec) / sizeof(float)))
static const Spec STAND = {47, 23.2f, 112, 34, 0, 0, 0, {{55, 0, -14, 0}, {111, 0, -6, 0}, {46, 0, -12, 0}, {104, 0, -4, 0}}, {150, 150, 158, 172, 186}};
static const Spec SPHINX = {50, 49, 110, 58, -1, 0, -7, {{66, 0, -90, 0}, {140, 0, -90, 0}, {64, 0, -90, 0}, {134, 0, -90, 0}}, {165, 178, 190, 200, 195}};
static const Spec BOW = {47, 24, 118, 58, 3, -.12f, -4, {{54, 0, -16, 0}, {150, 0, -90, 0}, {46, 0, -14, 0}, {144, 0, -90, 0}}, {140, 130, 128, 140, 160}};
/* eating (24 December): the sphinx with her head down at the food, a bite a little higher, and head up to chew */
static const Spec EAT_LOW = {50, 49, 111, 60, -1, 0, 12, {{66, 0, -90, 0}, {140, 0, -90, 0}, {64, 0, -90, 0}, {134, 0, -90, 0}}, {165, 178, 190, 200, 195}};
static const Spec EAT_BITE = {50, 49, 110.4f, 59.4f, -1, 0, 8.5f, {{66, 0, -90, 0}, {140, 0, -90, 0}, {64, 0, -90, 0}, {134, 0, -90, 0}}, {165, 178, 188, 192, 180}};
static const Spec EAT_UP = {50, 49, 110, 58, -1, 0, -1, {{66, 0, -90, 0}, {140, 0, -90, 0}, {64, 0, -90, 0}, {134, 0, -90, 0}}, {165, 178, 186, 186, 170}};
/* the ten held frames: sphinx -> stretch -> standing, then standing -> sphinx; and the four she eats with */
static const struct { const Spec *a, *b; float u; } STILLS[] = {
    {&SPHINX, &SPHINX, 0}, {&SPHINX, &BOW, .4f}, {&SPHINX, &BOW, .8f}, {&BOW, &BOW, 0}, {&BOW, &STAND, .35f},
    {&BOW, &STAND, .7f}, {&STAND, &STAND, 0}, {&STAND, &SPHINX, .3f}, {&STAND, &SPHINX, .6f}, {&STAND, &SPHINX, .85f},
    {&SPHINX, &EAT_LOW, .5f}, {&EAT_LOW, &EAT_LOW, 0}, {&EAT_BITE, &EAT_BITE, 0}, {&EAT_UP, &EAT_UP, 0}};
#define NSTILL 14
#define ST_EAT 10
#define ST_STAND 6
static void spec_at(int i, Spec *o)
{
    const float *p = (const float *)STILLS[i].a, *q = (const float *)STILLS[i].b;
    float *r = (float *)o, u = STILLS[i].u;
    int k;
    for (k = 0; k < NSPEC; k++) r[k] = p[k] + (q[k] - p[k]) * u;
}
static void pose_still(const Spec *s, Pose *ps)
{
    int l;
    memset(ps, 0, sizeof *ps);
    ps->still = 1; ps->hip.x = s->hx; ps->hip.y = s->hy; ps->sh.x = s->sx; ps->sh.y = s->sy;
    ps->arch = s->arch; ps->pel = s->pel; ps->head = s->head;
    for (l = 0; l < 5; l++) ps->tl[l] = s->tl[l];
    for (l = 0; l < 4; l++) {
        const float *g = s->lg[l];
        float far = (l == FH || l == FF) ? 1.f : 0.f, toe = g[3];
        Leg *L = &ps->L[l];
        V2 a, foot, d, k, w;
        if (l == NH || l == FH) {
            a = ps->hip; a.x += far; foot.x = g[0] + far; foot.y = GRD - 3 - g[1];
            d = dirv(g[2]); w.x = foot.x + 18 * d.x; w.y = foot.y + 18 * d.y;
            ik(a, w, 20.5f, 22, -1, &k, &w);
            L->j[4].x = foot.x + 7.5f * cosf(toe * PI_ / 180); L->j[4].y = foot.y - 7.5f * sinf(toe * PI_ / 180);
        } else {
            a = ps->sh; a.x += far; foot.x = g[0] + far; foot.y = GRD - 2.6f - g[1];
            d = dirv(g[2]); w.x = foot.x + 8.5f * d.x; w.y = foot.y + 8.5f * d.y;
            ik(a, w, 17, 20.5f, 1, &k, &w);
            L->j[4].x = foot.x + 7 * cosf(toe * PI_ / 180); L->j[4].y = foot.y - 7 * sinf(toe * PI_ / 180);
        }
        L->j[0] = a; L->j[1] = k; L->j[2] = w; L->j[3] = foot; L->p = 0;
    }
}

/* -------------------------------------------------------------- frame ---- */
static int nearest_col(float r, float g, float b)
{
    int ri = (int)clampf(r, 0, 255) >> 3, gi = (int)clampf(g, 0, 255) >> 3, bi = (int)clampf(b, 0, 255) >> 3, k = (ri << 10) | (gi << 5) | bi;
    if (!lut[k]) {
        int i, best = 0; long bd = 1L << 30;
        for (i = 0; i < ncols; i++) {
            const unsigned char *p = dat_palette + cols[i] * 3;
            long dr = p[0] - (ri * 8 + 4), dg = p[1] - (gi * 8 + 4), db = p[2] - (bi * 8 + 4), d = dr * dr + dg * dg + db * db;
            if (d < bd) { bd = d; best = cols[i]; }
        }
        lut[k] = (unsigned char)best;
    }
    return lut[k];
}
/* one frame onto a CG_W x CG_H canvas, its (CG_PX, CG_PY) on the feet line under her middle */
/* One frame is made in seven steps, so a busy program can do one a pass: none is more than about a sixth of it. */
#define NSTEP 7
static void frame_step(int st, const Pose *ps, unsigned char *out)
{
    int x, y;
    switch (st) {
    case 0: memset(cv, 0, sizeof cv); memset(al, 0, sizeof al); memset(LEGS, 0, sizeof LEGS); skin_place(ps); break;
    case 1: skin_mend(); break;
    case 2: leg(&ps->L[FF], 0, 1); over(0); break;
    case 3: leg(&ps->L[FH], 1, 1); over(0); break;
    case 4:
        tail(ps);
        shade(trm, trbox, 0.8f);
        for (y = trbox.y0; y < trbox.y1; y++) for (x = trbox.x0; x < trbox.x1; x++) if (trm[y][x]) {
            LEGS[y][x] = 0; al[y][x] = 1; memcpy(cv[y][x], RGB[vi[y][x] * SW + ui[y][x]], 3 * sizeof(float));
        }
        break;
    case 5: leg(&ps->L[NF], 0, 0); over(1); break;
    case 6:
        leg(&ps->L[NH], 1, 0); over(1);
        for (y = 0; y < CG_H; y++) for (x = 0; x < CG_W; x++) {
            int X = x + CG_X0, Y = y + CG_Y0;
            out[y * CG_W + x] = al[Y][X] ? (unsigned char)nearest_col(cv[Y][X][0], cv[Y][X][1], cv[Y][X][2]) : 0;
        }
        break;
    }
}

static const Asset *setup_src;
int catgait_begin(const Asset *src)
{
    static const float BELLY[] = {30,28, 33,38, 36,43, 40,47, 48,50, 55,50.5f, 60,48, 64,45, 80,45.5f, 90,44.5f, 100,44.5f, 113,45.5f, 119,42, 125,37, 131,33, 140,40};
    static const V2 rf[5] = {{108, 33}, {97.5f, 47}, {93, 60}, {92.8f, 68}, {100.5f, 71.3f}}, rh[4] = {{47, 24}, {58.5f, 43.5f}, {43, 55}, {40, 57}};
    unsigned seed = 12345;
    int i, x, y;
    char used[256];
    if (!src || src->w != SW || src->h != SH || !src->pix) return 0;
    if (setup_src == src) return 1;
    SRC = src->pix;
    memset(used, 0, sizeof used); ncols = 0;
    for (i = 0; i < SW * SH; i++) {
        const unsigned char *p = dat_palette + SRC[i] * 3;
        RGB[i][0] = p[0]; RGB[i][1] = p[1]; RGB[i][2] = p[2]; AL[i] = SRC[i] != 0;
        /* drawn in her fur colours; the greyed pinks under her painted paws are left out, so new toes stay cream */
        if (SRC[i] && !used[SRC[i]]) { used[SRC[i]] = 1; if (!(p[0] >= 60 && p[2] * 100 >= p[1] * 88)) cols[ncols++] = SRC[i]; }
    }
    for (y = 0; y < SH; y++) for (x = 0; x < SW; x++) TR[y * SW + x] = AL[y * SW + x] && y < ip((float)x, BELLY, NP(BELLY)) && x >= 31;
    for (i = 0; i < 64 * 128; i++) { seed = seed * 1103515245u + 12345u; NOI[i] = ((seed >> 8) & 0xFFFF) / 65536.0f; }
    curve(rf, 5, 3, &RF); curve(rh, 4, 3, &RH); curve(TREST, 6, 3, &RQ);
    leg_tables(); fix_setup();
    memset(lut, 0, sizeof lut);
    setup_src = src;
    return 1;
}

/* ------------------------------------------- head-on and tail-on walks ---- */
/* Her two paintings, cf_0 (coming towards us) and cb_0 (going away), cut into body, two legs and the tail
   (views.py).  Each leg is moved by the gait's own footfall: on the floor it drifts from in front of her to
   behind (nearer the viewer is lower on the screen), then lifts and swings; the lower down a pixel of the leg,
   the more it moves.  The body sways over the planted foreleg and bobs twice a stride, the head steadier than
   the shoulders; the tail swings.  Going away, a lifted hind paw shows its pads. */
#define VW 66           /* the paintings' sizes; anything else and the views are left to the painted frames */
#define VH 81
#define VBW 93
#define VPX 4           /* room round the painting on the frame */
#define VPY 3
static const unsigned char *vpix[2];
static unsigned char vreg[2][VH * VBW];
static unsigned char pad_pink, pad_dark;
static int inpoly(float x, float y, const float *p, int n)
{
    int i, j, c = 0;
    for (i = 0, j = n - 1; i < n; j = i++)
        if (((p[2 * i + 1] > y) != (p[2 * j + 1] > y)) && x < (p[2 * j] - p[2 * i]) * (y - p[2 * i + 1]) / (p[2 * j + 1] - p[2 * i + 1]) + p[2 * i]) c = !c;
    return c;
}
static const float FL1[] = {17,49, 35,49, 35,71, 43,73, 43,81, 17,81}, FL2[] = {35,47, 55,47, 55,81, 35,81}, FTL[] = {0,50, 17,50, 19,62, 17,75, 0,75};
static const float BL1[] = {39,49, 61,49, 61,81, 39,81}, BL2[] = {61,47, 81,47, 81,81, 61,81}, BTL[] = {0,52, 30,52, 48,54, 50,62, 30,70, 0,70};
static int pal_near(int r, int g, int b)
{
    int i, best = 1; long bd = 1L << 30;
    for (i = 1; i < 256; i++) {
        const unsigned char *p = dat_palette + i * 3;
        long dr = p[0] - r, dg = p[1] - g, db = p[2] - b, d = dr * dr + dg * dg + db * db;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
#define VDUTY 0.62f
static void stepq(float p, float *q, float *l)        /* fore-aft -1..1 (1 = forward) and lift 0..1 of one paw */
{
    p -= floorf(p);
    if (p < VDUTY) { *q = 1 - 2 * p / VDUTY; *l = 0; }
    else { float t = (p - VDUTY) / (1 - VDUTY); *q = -1 + 2 * (3 * t * t - 2 * t * t * t); *l = powf(sinf(PI_ * t), 1.2f); }
}
static signed char vz[VH + 2 * VPY][VBW + 2 * VPX];
static void view_frame(int back, float t, Asset *a)
{
    const unsigned char *S = vpix[back], *R = vreg[back];
    int w = back ? VBW : VW, h = VH, W = w + 2 * VPX, H = h + 2 * VPY, x, y, i;
    float q[2], l[2], sway = sinf(2 * PI_ * (t - .1f)), bob = cosf(4 * PI_ * (t - .05f)), kr[VH];
    unsigned char *out = a->pix;
    stepq(t, &q[0], &l[0]); stepq(t + .5f, &q[1], &l[1]);
    memset(out, 0, W * H); memset(vz, -1, sizeof vz);
    for (y = 0; y < h; y++) kr[y] = y + .5f < 49 ? 0 : powf((y + .5f - 49) / (h - 49), 1.3f);
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) {
        unsigned char c = S[y * w + x];
        int r = R[y * w + x], pr = 1, sx, sy;
        float X = x + .5f, Y = y + .5f;
        if (!c) continue;
        if (r == 1 || r == 2) {
            float k = kr[y], per = (back ? -2.2f : 2.2f) * q[r - 1];
            Y += (per - (back ? 6 : 7) * l[r - 1]) * k; X += .6f * sway * (1 - k); pr = back ? 1 : 2;
        } else if (r == 3) {
            float an, cx, cy, dx, dy, sn, cs;
            if (!back) { an = 10 * sinf(2 * PI_ * t); cx = 17; cy = 58; pr = 0; }
            else { float d = X < 48 ? (48 - X) / 48 : 0; an = 9 * sinf(2 * PI_ * (t - .15f)) * powf(d, .7f); cx = 48; cy = 58; pr = 3; }
            an *= PI_ / 180; sn = sinf(an); cs = cosf(an); dx = X - cx; dy = Y - cy;
            X = cx + dx * cs - dy * sn; Y = cy + dx * sn + dy * cs;
        } else {
            Y += .7f * bob; X += .6f * sway;
            if (!back && y < 36) { Y -= .6f * bob; X += .3f * sway; }          /* the head is steadier than the shoulders */
            if (back && y > 14 && y < 50) Y += .48f * (l[0] - l[1]) * (x < 61 ? 1 : -1);    /* the hip over a lifted leg rises */
        }
        for (i = 0; i < 4; i++) {
            sx = ifl(X + (i & 1 ? .25f : -.25f) + VPX); sy = ifl(Y + (i & 2 ? .25f : -.25f) + VPY);
            if (sx >= 0 && sx < W && sy >= 0 && sy < H && pr >= vz[sy][sx]) { out[sy * W + sx] = c; vz[sy][sx] = (signed char)pr; }
        }
    }
    if (back) for (i = 0; i < 2; i++) {                    /* a hind paw lifting away from us shows its pads */
        int cx = (i ? 70 : 50) + VPX, by, xx, yy;
        if (l[i] < .3f) continue;
        by = ifl(h + VPY - 2 - 2.2f * q[i] - 6 * l[i]);
        for (yy = -3; yy <= 0; yy++) for (xx = -3; xx <= 3; xx++) {
            float e = (xx / 3.4f) * (xx / 3.4f) + ((yy + 1.5f) / 2.2f) * ((yy + 1.5f) / 2.2f);
            if (e <= 1 && by + yy >= 0 && by + yy < H) out[(by + yy) * W + cx + xx] = e > .55f ? pad_dark : pad_pink;
        }
        for (xx = -3; xx <= 3; xx += 3) if (by - 5 >= 0) { out[(by - 5) * W + cx + xx] = pad_pink; out[(by - 4) * W + cx + xx] = pad_dark; }
    }
}
static int views_on = 0;
void catgait_views(const Asset *front, const Asset *back)
{
    int b, x, y;
    views_on = 0;
    if (!front || !back || front->w != VW || front->h != VH || back->w != VBW || back->h != VH || !front->pix || !back->pix) return;
    vpix[0] = front->pix; vpix[1] = back->pix;
    for (b = 0; b < 2; b++) {
        int w = b ? VBW : VW;
        for (y = 0; y < VH; y++) for (x = 0; x < w; x++) {
            float X = (float)x, Y = (float)y;
            int r = 0;
            if (!vpix[b][y * w + x]) { vreg[b][y * w + x] = 0; continue; }
            if (inpoly(X, Y, b ? BL1 : FL1, b ? 4 : 6)) r = 1;
            else if (inpoly(X, Y, b ? BL2 : FL2, 4)) r = 2;
            if (inpoly(X, Y, b ? BTL : FTL, b ? 6 : 5)) r = 3;
            vreg[b][y * w + x] = (unsigned char)r;
        }
    }
    pad_pink = (unsigned char)pal_near(222, 140, 132); pad_dark = (unsigned char)pal_near(120, 62, 58);
    views_on = 1;
}
void catgait_view_size(int back, int *w, int *h, int *px, int *py)
{
    *w = (back ? VBW : VW) + 2 * VPX; *h = VH + 2 * VPY; *px = (back ? VBW : VW) / 2 + VPX; *py = VH - 1 + VPY;
}

/* ------------------------------------------------ the sets, made bit by bit ---- */
/* every frame she has: walk 16, gallop 16, held poses 14, head-on 12, tail-on 12; then two made on the spot
   that melt the painted curl into the sphinx */
#define F_WALK 0
#define F_RUN (F_WALK + CG_N)
#define F_STILL (F_RUN + CG_N)
#define F_FRONT (F_STILL + NSTILL)
#define F_BACK (F_FRONT + CG_VIEW_N)
#define F_ALL (F_BACK + CG_VIEW_N)
static Asset set[F_ALL + 2];
static unsigned char ready[F_ALL];
static short order[F_ALL]; static int norder;
static int job = 0, step = 0;           /* job: which frame of the order; step: how far through it */
static Pose jp;
static int nsteps(int f) { return f >= F_FRONT ? 1 : NSTEP; }
/* her mouth (the corner of the painted muzzle, 151,26) and the tilt of her head, carried with the body like
   every other painted pixel: what she carries is held there, frame by frame */
static float mouth_x[F_ALL], mouth_y[F_ALL], head_a[F_ALL];
static void head_at(int f, const Pose *ps)
{
    Carry c;
    float X1, Y1, X2, Y2, W;
    carry_setup(ps, &c); carry_cols(&c);
    carry(ps, &c, 151, 26, &X1, &Y1, &W); carry(ps, &c, 138, 16, &X2, &Y2, &W);
    mouth_x[f] = X1 - 79; mouth_y[f] = Y1 - 73;
    head_a[f] = atan2f(Y1 - Y2, X1 - X2) - atan2f(10, 13);
}
static int make_begin(int f)
{
    Asset *a = &set[f];
    int side = f < F_FRONT;
    if (!a->pix) {
        if (side) { a->w = CG_W; a->h = CG_H; a->px = OX + 79 - CG_X0; a->py = OY + 73 - CG_Y0; }
        else catgait_view_size(f >= F_BACK, &a->w, &a->h, &a->px, &a->py);
        a->pix = (unsigned char *)malloc(a->w * a->h);
        if (!a->pix) return 0;
        a->name[0] = 'c'; a->name[1] = 'g';
    }
    if (f < F_RUN) pose(&WALK, (float)(f - F_WALK) / CG_N, &jp);
    else if (f < F_STILL) pose(&RUN, (float)(f - F_RUN) / CG_N, &jp);
    else if (f < F_FRONT) { Spec sp; spec_at(f - F_STILL, &sp); pose_still(&sp, &jp); }
    if (f < F_FRONT) head_at(f, &jp);
    return 1;
}
static void make_step(int f, int st)
{
    if (f >= F_FRONT) view_frame(f >= F_BACK, (float)((f - F_FRONT) % CG_VIEW_N) / CG_VIEW_N, &set[f]);
    else frame_step(st, &jp, set[f].pix);
}
static void plan(void)
{
    static const unsigned char ord[CG_N] = {0, 8, 4, 12, 2, 10, 6, 14, 1, 9, 5, 13, 3, 11, 7, 15};
    static const unsigned char sto[NSTILL] = {ST_STAND, 0, 3, 1, 2, 4, 5, 7, 8, 9, 10, 11, 12, 13};
    int i;
    norder = 0;
    for (i = 0; i < CG_N; i++) order[norder++] = (short)(F_WALK + ord[i]);
    for (i = 0; i < NSTILL; i++) order[norder++] = (short)(F_STILL + sto[i]);
    if (views_on) {
        for (i = 0; i < CG_VIEW_N; i++) order[norder++] = (short)(F_FRONT + i);
        for (i = 0; i < CG_VIEW_N; i++) order[norder++] = (short)(F_BACK + i);
    }
    for (i = 0; i < CG_N; i++) order[norder++] = (short)(F_RUN + ord[i]);
}
int catgait_step(void)
{
    int f;
    if (!setup_src) return 0;
    if (!norder) plan();
    while (job < norder && ready[order[job]]) { job++; step = 0; }
    if (job >= norder) return 0;
    f = order[job];
    if (step == 0 && !make_begin(f)) { job = norder; return 0; }
    make_step(f, step);
    if (++step == nsteps(f)) { ready[f] = 1; step = 0; job++; }
    return job < norder;
}
void catgait_finish(void) { while (catgait_step()) ; }
/* a frame wanted now: made at once if it is not yet (the job in hand, if any, starts again) */
static const Asset *need(int f)
{
    int st;
    if (!setup_src || f < 0 || f >= F_ALL) return NULL;
    if (f >= F_FRONT && !views_on) return NULL;
    if (!ready[f]) {
        if (!make_begin(f)) return NULL;
        for (st = 0; st < nsteps(f); st++) make_step(f, st);
        ready[f] = 1; step = 0;
    }
    return &set[f];
}
/* frame k of the set, or the nearest one before it that is made; NULL if none is */
const Asset *catgait_get(int run, int k)
{
    int i, b = run ? F_RUN : F_WALK;
    if (!setup_src) return NULL;
    k = ((k % CG_N) + CG_N) % CG_N;
    for (i = 0; i < CG_N; i++) { int j = (k - i + CG_N) % CG_N; if (ready[b + j]) return &set[b + j]; }
    return NULL;
}
const Asset *catgait_view(int back, int k)
{
    k = ((k % CG_VIEW_N) + CG_VIEW_N) % CG_VIEW_N;
    return need((back ? F_BACK : F_FRONT) + k);
}
const Asset *catgait_stand(void) { return need(F_STILL + ST_STAND); }
const Asset *catgait_eat(int k) { return need(F_STILL + ST_EAT + (k & 3)); }
/* Getting up: the painted curl melts into the sphinx, she stretches with her rump up, then stands.  Lying down
   is standing -> sphinx -> the curl.  The melt is an ordered dither of the two pictures, made here. */
static const Asset *mix_curl; static int mix_cx, mix_cy;
static void make_mix(void)
{
    static const unsigned char bay[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    const Asset *sp = need(F_STILL);
    int m, x, y;
    if (!sp) return;
    for (m = 0; m < 2; m++) {
        Asset *a = &set[F_ALL + m];
        int thr = m ? 5 : 11;           /* how much of the curl is left: two thirds, then one third */
        if (!a->pix) { *a = *sp; a->pix = (unsigned char *)malloc(sp->w * sp->h); if (!a->pix) return; }
        for (y = 0; y < a->h; y++) for (x = 0; x < a->w; x++) {
            int cx = x - a->px - mix_cx, cy = y - a->py - mix_cy, c = 0;
            if (mix_curl && cx >= 0 && cy >= 0 && cx < mix_curl->w && cy < mix_curl->h) c = mix_curl->pix[cy * mix_curl->w + cx];
            a->pix[y * a->w + x] = bay[y & 3][x & 3] < thr ? (unsigned char)c : sp->pix[y * sp->w + x];
        }
    }
}
const Asset *catgait_rise(int lie, int k, const Asset *curl, int cx, int cy)
{
    static const signed char up[CG_RISE_N] = {-1, -2, 0, 1, 2, 3, 3, 4, 5, 6}, down[CG_LIE_N] = {6, 7, 8, 9, 0, -2, -1};
    int s;
    if (!setup_src) return NULL;
    if (k < 0) k = 0;
    if (lie && k >= CG_LIE_N) k = CG_LIE_N - 1;
    if (!lie && k >= CG_RISE_N) k = CG_RISE_N - 1;
    s = lie ? down[k] : up[k];
    if (s >= 0) return need(F_STILL + s);
    if (!curl || !curl->pix) return need(F_STILL);
    if (curl != mix_curl || cx != mix_cx || cy != mix_cy || !set[F_ALL].pix) { mix_curl = curl; mix_cx = cx; mix_cy = cy; make_mix(); }
    return set[F_ALL + (s == -1 ? 0 : 1)].pix ? &set[F_ALL + (s == -1 ? 0 : 1)] : need(F_STILL);
}
void catgait_size(int *w, int *h, int *px, int *py) { *w = CG_W; *h = CG_H; *px = OX + 79 - CG_X0; *py = OY + 73 - CG_Y0; }
int catgait_kind(const Asset *a)
{
    if (a < &set[0] || a >= &set[F_ALL + 2]) return 0;
    if (a >= &set[F_FRONT] && a < &set[F_BACK]) return 2;
    if (a >= &set[F_BACK] && a < &set[F_ALL]) return 3;
    return 1;
}
int catgait_is(const Asset *a) { return catgait_kind(a) != 0; }
/* where her mouth is, from the feet point, facing right, and how far her head is tipped (radians, + = nose down) */
void catgait_mouth(const Asset *a, int *dx, int *dy)
{
    float x, y, t;
    catgait_mouthf(a, &x, &y, &t);
    *dx = (int)floorf(x + .5f); *dy = (int)floorf(y + .5f);
}
void catgait_mouthf(const Asset *a, float *dx, float *dy, float *tilt)
{
    int f = (int)(a - &set[0]);
    *dx = 72; *dy = -47; *tilt = 0;
    if (a < &set[0] || a >= &set[F_ALL + 2]) return;
    if (f >= F_ALL) f = F_STILL;                 /* the melt: as the sphinx */
    if (f < F_FRONT && ready[f]) { *dx = mouth_x[f]; *dy = mouth_y[f]; *tilt = head_a[f]; }
}
