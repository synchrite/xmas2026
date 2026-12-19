/* The sky as it really stands over Seattle.  From out on the Sound the city is to the east, so this
 * is the eastern sky at 47.6 north, from eight o'clock on Christmas Eve: the Pleiades and Taurus
 * high, Orion coming up over the mountains, Capella and the Twins to the left, Sirius later on.
 * It turns about the true pole, an hour of the night every hundred seconds, so the stars climb to
 * the right as they do there.  At six in the morning they go out and it is evening again. */
#include "starmap.h"
#define NNAMED ((int)(sizeof starmap / sizeof *starmap))
#define NSTAR  (NNAMED + 1800)
#define SKY_LST 2.08f           /* sidereal hours at 8 pm, 24 December, 122.4 west */
#define SKY_LEN 1000.0f         /* seconds of it before it begins again */
static struct { float x, y, z; short sx, sy; unsigned char lv, kind, ph; } star[NSTAR];      /* kind: 0 plain, else a bright one's tint */

static int moon_x(float off) { return TW - 86 - (int)(off * 0.012f) % (TW + 160); }

static void __attribute__((optimize("Os"))) sky_turn(int from, int step, float hours)
{
    float a = hours * 0.2617994f, cl = cosf(a), sl = sinf(a);
    int i;
    for (i = from; i < NSTAR; i += step) {
        float u = star[i].x * cl + star[i].y * sl, e = star[i].y * cl - star[i].x * sl;      /* e: towards the east */
        float n = star[i].z * 0.6743f - u * 0.7385f, up = star[i].z * 0.7385f + u * 0.6743f;
        float r = -n, f = e * 0.8480f + up * 0.5299f, v = up * 0.8480f - e * 0.5299f, k;       /* we face due east, 32 degrees up */
        star[i].sx = -1;
        if (up < -0.5f || f < 0.1f) continue;         /* a little below the horizon too: looking up past the town, the sky goes on down the picture */
        k = 344 / (1 + f);
        r = TW / 2 + r * k; v = 105 - v * k;
        if (r < 0 || r >= TW || v < -100 || v >= MTN_BASE - 16 + PAN_H * 42 / 100) continue;
        star[i].sx = (short)r; star[i].sy = (short)floorf(v);
    }
}

static void __attribute__((optimize("Os"))) build_sky(void)
{
    int i;
    for (i = 0; i < NSTAR; i++) {
        float ra, sd, cd;
        if (i < NNAMED) {
            unsigned s = starmap[i];
            int m = (s >> 5) & 15, tint = (s >> 3) & 3;
            float d = ((s >> 9) & 2047) * 0.00153472f - 1.5707963f;
            ra = (s >> 20) * 0.00153398f; sd = sinf(d); cd = cosf(d);
            star[i].lv = (unsigned char)(m < 10 ? 11 : m < 11 ? 9 : m < 13 ? 7 : 6);        /* the figures stand out of the dust */
            star[i].kind = (unsigned char)(m < 7 ? (tint ? tint : 4) : 0);
        } else {                        /* the faint ones, thicker along the Milky Way where it really runs */
            float b;
            int k = (int)(frnd() * 100);
            do {
                ra = frnd() * 6.2831853f; sd = frnd() * 2 - 1; cd = sqrtf(1 - sd * sd);
                b = sd * 0.456f + cd * 0.890f * cosf(ra - 3.366f);
            } while (fabsf(b) > 0.17f && frnd() > 0.45f);
            star[i].lv = (unsigned char)(k < 82 ? 2 : k < 97 ? 3 : 4); star[i].kind = 0;
        }
        star[i].x = cd * cosf(ra); star[i].y = cd * sinf(ra); star[i].z = sd;
        star[i].ph = (unsigned char)(frnd() * 255);
    }
    sky_turn(0, 1, SKY_LST);
}

static void draw_sky(float t, float off)
{
    static int turn = 0;
    float at = fmodf(t, SKY_LEN), out = 0;
    int i, mx = moon_x(off), my = 54 + PAN(40), sh = PAN(28);
    if (at > SKY_LEN - 5) out = (at - SKY_LEN + 5) / 5;
    else if (t > SKY_LEN && at < 7) out = at < 2 ? 1 : (7 - at) / 5;
    turn = (turn + 1) & 31;
    sky_turn(turn, 32, SKY_LST + at * 0.01f);
    int low = MTN_BASE - 14 + PAN(70);          /* the mountains go down faster than the stars: fill what opens between */
    if (low > TH) low = TH;
    for (i = 0; i < NSTAR; i++) {
        int x = star[i].sx, y = star[i].sy + sh, lv = star[i].lv;
        unsigned char *d, was;
        if (x < 0 || y < 0 || y >= low) continue;
        if (star[i].ph < out * 256) continue;
        if ((x - mx) * (x - mx) + (y - my) * (y - my) < 110) continue;
        d = fb + y * TW + x; was = *d;
        if (was >= P_PLASMA + 10) continue;             /* a bright curtain hides it, a faint one does not */
        if (!star[i].kind) {                            /* a real star shimmers, it does not blink */
            float a = t * 0.9f + star[i].ph * 0.0246f;
            lv -= (int)((lv > 4 ? 1.6f : 0.9f) * (0.5f - 0.5f * sinf(a) * sinf(a * 2.3f)) + 0.3f);
            if (was && lv > 1) lv--;
            *d = (unsigned char)(P_SNOW + (lv < 1 ? 1 : lv));
        } else {                                        /* the bright few, in their own tint and with a little glow */
            static const unsigned char hue[5] = {0, 3, 1, 0, 0};
            int c = star[i].kind == 4 ? P_SNOW + lv : P_BAUBLE + hue[star[i].kind] * 6 + 5;
            int g = star[i].kind == 4 ? P_SNOW + 2 : P_BAUBLE + hue[star[i].kind] * 6 + 1;
            *d = (unsigned char)c;
            if (x > 0 && x < TW - 1 && y > 0 && y < TH - 1) {
                if (!d[-1]) d[-1] = (unsigned char)g;
                if (!d[1]) d[1] = (unsigned char)g;
                if (!d[-TW]) d[-TW] = (unsigned char)g;
                if (!d[TW]) d[TW] = (unsigned char)g;
            }
        }
    }
}
