/* SPDX-License-Identifier: MPL-2.0 */
#include "lift.h"
#include "fastmath.h"

static int gest_of(int note) { return note == 60 ? G_NOISE : note == 62 ? G_TONE : note == 64 ? G_DOWN : note == 65 ? G_IMPACT : note == 67 ? G_REV : -1; }
void lift_defaults(lift_set_t *s) { s->beats = 16.0f; s->tune = 57.0f; s->level = 0.7f; }
void lift_init(lift_t *t, float rate)
{
    int i, k;
    t->rate = rate; t->rng = 4242u;
    for (i = 0; i < G_N; i++) { gest_t *g = &t->g[i]; g->on = g->held = 0; g->p = g->t = g->vel = g->gain = 0.0f; for (k = 0; k < 8; k++) g->s[k] = 0.0f; for (k = 0; k < 3; k++) g->ph[k] = 0.31f * (float)k; }
}
void lift_on(lift_t *t, int note, int vel)
{
    int k = gest_of(note), j;
    gest_t *g;
    if (k < 0 || vel <= 0) return;
    g = &t->g[k];
    g->on = g->held = 1; g->p = g->t = 0.0f; g->gain = 1.0f; g->vel = (float)vel * (1.0f / 127.0f);
    for (j = 0; j < 8; j++) g->s[j] = 0.0f;
}
void lift_off(lift_t *t, int note) { int k = gest_of(note); if (k >= 0 && k != G_IMPACT) t->g[k].held = 0; }
void lift_all_off(lift_t *t) { int k; for (k = 0; k < G_N; k++) t->g[k].held = 0; }

#define SVF(g, k, s1, s2, x, lo, bp, hi) do { float _a1 = 1.0f / (1.0f + (g) * ((g) + (k))), _v3 = (x) - (s2), _v1 = _a1 * (s1) + (g) * _a1 * _v3, \
    _v2 = (s2) + (g) * _a1 * (s1) + (g) * (g) * _a1 * _v3; (s1) = 2.0f * _v1 - (s1); (s2) = 2.0f * _v2 - (s2); lo = _v2; bp = _v1; hi = (x) - (k) * _v1 - _v2; } while (0)
static inline float nz(lift_t *t) { t->rng = t->rng * 1664525u + 1013904223u; return (float)(int32_t)t->rng * (1.0f / 2147483648.0f); }
static inline float tun(float rate, float hz) { float f = hz / rate; return fm_tanf(3.14159265f * (f > 0.45f ? 0.45f : f)); }
static inline float blep(float p, float dt) { if (p < dt) { p /= dt; return p + p - p * p - 1.0f; } if (p > 1.0f - dt) { p = (p - 1.0f) / dt; return p * p + p + p + 1.0f; } return 0.0f; }

void lift_render(lift_t *t, const lift_set_t *s, float bpm, float *l, float *r, uint32_t n)
{
    const float dt = 1.0f / t->rate, len = (s->beats < 0.25f ? 0.25f : s->beats) * 60.0f / (bpm < 30.0f ? 30.0f : bpm);
    const float dp = dt / len, krel = fm_expf(-dt / 0.006f), ghp = tun(t->rate, 260.0f);
    uint32_t i, done = 0;
    int k;
    for (i = 0; i < n; i++) l[i] = r[i] = 0.0f;
    for (k = 0; k < G_N; k++) {
        gest_t *g = &t->g[k];
        if (!g->on) continue;
        for (done = 0; done < n; ) {
            uint32_t m = n - done > 32u ? 32u : n - done;             /* the sweep's filter is set 1400 times a second */
            float p = g->p > 1.0f ? 1.0f : g->p, q = k == G_DOWN ? 1.0f - p : p, lo, bp, hi, gf, kq, lev, x, y;
            float *L = l + done, *R = r + done;
            switch (k) {
            case G_NOISE: case G_DOWN:
                gf = tun(t->rate, 320.0f * fm_exp2f(q * 4.9f)); kq = 1.0f / (0.9f + 4.5f * q);
                lev = (0.07f + 0.93f * q * fm_sqrtf(q)) * (0.35f + 0.65f * kq) * 0.75f;
                for (i = 0; i < m; i++) {
                    SVF(gf, kq, g->s[0], g->s[1], nz(t), lo, bp, hi); SVF(ghp, 1.4f, g->s[4], g->s[5], bp, lo, x, hi); x = hi;
                    SVF(gf, kq, g->s[2], g->s[3], nz(t), lo, bp, hi); SVF(ghp, 1.4f, g->s[6], g->s[7], bp, lo, y, hi); y = hi;
                    L[i] += x * lev * g->gain * g->vel * s->level; R[i] += y * lev * g->gain * g->vel * s->level;
                    if (!g->held) g->gain *= krel;
                }
                break;
            case G_TONE: {
                static const float DET[3] = {1.0f, 1.007f, 0.994f}, PL[3] = {0.7f, 1.0f, 0.2f}, PR[3] = {0.7f, 0.2f, 1.0f};
                float hz = 440.0f * fm_exp2f((s->tune - 69.0f) * (1.0f / 12.0f) + 2.0f * p);
                int o;
                gf = tun(t->rate, 700.0f * fm_exp2f(p * 3.6f)); lev = (0.12f + 0.88f * p) * 0.22f;
                for (i = 0; i < m; i++) {
                    float sl = 0.0f, sr = 0.0f;
                    for (o = 0; o < 3; o++) { float inc = hz * DET[o] * dt, w = 2.0f * g->ph[o] - 1.0f - blep(g->ph[o], inc);
                        g->ph[o] += inc; if (g->ph[o] >= 1.0f) g->ph[o] -= 1.0f; sl += w * PL[o]; sr += w * PR[o]; }
                    SVF(gf, 0.9f, g->s[0], g->s[1], sl, lo, bp, hi); SVF(ghp, 1.4f, g->s[4], g->s[5], lo, lo, bp, hi); x = hi;
                    SVF(gf, 0.9f, g->s[2], g->s[3], sr, lo, bp, hi); SVF(ghp, 1.4f, g->s[6], g->s[7], lo, lo, bp, hi); y = hi;
                    L[i] += x * lev * g->gain * g->vel * s->level; R[i] += y * lev * g->gain * g->vel * s->level;
                    if (!g->held) g->gain *= krel;
                }
                break; }
            case G_IMPACT: {
                float e1 = fm_expf(-g->t / 0.28f), e2 = fm_expf(-g->t / 0.55f), hz = 36.0f + 90.0f * fm_expf(-g->t / 0.07f);
                gf = tun(t->rate, 250.0f + 6500.0f * fm_expf(-g->t / 0.45f));
                for (i = 0; i < m; i++) {
                    float sub;
                    g->ph[0] += hz * dt; if (g->ph[0] >= 1.0f) g->ph[0] -= 1.0f;
                    sub = fm_sin_turns(g->ph[0]) * e1 * 0.75f;
                    SVF(gf, 1.2f, g->s[0], g->s[1], nz(t), lo, bp, hi); x = lo; SVF(gf, 1.2f, g->s[2], g->s[3], nz(t), lo, bp, hi); y = lo;
                    L[i] += (sub + x * e2 * 0.4f) * g->vel * s->level; R[i] += (sub + y * e2 * 0.4f) * g->vel * s->level;
                }
                if (g->t > 5.0f) g->on = 0;
                break; }
            default:                                                 /* the reverse crash: bright noise that swells, then stops */
                gf = tun(t->rate, 5000.0f); lev = fm_expf(-(1.0f - p) * 5.0f) * 0.45f;
                for (i = 0; i < m; i++) {
                    SVF(gf, 1.2f, g->s[0], g->s[1], nz(t), lo, bp, hi); x = hi; SVF(gf, 1.2f, g->s[2], g->s[3], nz(t), lo, bp, hi); y = hi;
                    L[i] += x * lev * g->gain * g->vel * s->level; R[i] += y * lev * g->gain * g->vel * s->level;
                    if (!g->held) g->gain *= krel;
                }
                if (g->p >= 1.0f) g->held = 0;
                break;
            }
            g->p += dp * (float)m; g->t += dt * (float)m;
            if (k == G_DOWN && g->p >= 1.0f) g->held = 0;
            if (k != G_IMPACT && !g->held && g->gain < 0.0001f) { g->on = 0; break; }
            done += m;
        }
    }
}
