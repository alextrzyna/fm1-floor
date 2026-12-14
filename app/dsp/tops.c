/* SPDX-License-Identifier: MPL-2.0 */
#include "tops.h"
#include "fastmath.h"

static int drum_of(int note)
{
    switch (note) { case 42: case 44: return T_CH; case 46: return T_OH; case 39: return T_CLAP; case 38: case 40: return T_SNARE;
                    case 51: return T_RIDE; case 49: return T_CRASH; case 70: return T_SHAKER; default: return -1; }
}
void tops_defaults(tops_set_t *s)
{
    static const float LV[T_N] = {0.55f, 0.5f, 0.6f, 0.65f, 0.45f, 0.55f, 0.4f}, PN[T_N] = {0.44f, 0.58f, 0.5f, 0.5f, 0.66f, 0.38f, 0.3f};
    int i;
    for (i = 0; i < T_N; i++) { s->d[i].tune = 0.5f; s->d[i].decay = 0.5f; s->d[i].level = LV[i]; s->d[i].pan = PN[i]; }
    s->sel = 0;
}
void tops_init(tops_t *t, float rate)
{
    int i;
    t->rate = rate; t->rng = 777u;
    for (i = 0; i < T_N; i++) { drum_t *d = &t->d[i]; d->on = d->choke = 0; d->t = d->vel = d->env = d->ph1 = d->ph2 = 0.0f; d->f.a1 = d->f.a2 = d->f.b1 = d->f.b2 = 0.0f; }
    for (i = 0; i < 6; i++) t->sq[i] = 0.13f * (float)i;
}
void tops_cc(tops_set_t *s, int cc, int value)
{
    const float v = (float)value * (1.0f / 127.0f);
    if (cc == 12) { int d = drum_of(value); if (d >= 0) s->sel = d; }
    else if (cc == 13) s->d[s->sel].tune = v;
    else if (cc == 14) s->d[s->sel].decay = v;
    else if (cc == 15) s->d[s->sel].level = v;
    else if (cc == 16) s->d[s->sel].pan = v;
}
void tops_on(tops_t *t, const tops_set_t *s, int note, int vel)
{
    int k = drum_of(note);
    drum_t *d;
    (void)s;
    if (k < 0 || vel <= 0) return;
    d = &t->d[k];
    d->on = 1; d->choke = 0; d->t = 0.0f; d->env = 1.0f; d->ph1 = d->ph2 = 0.0f; d->vel = (float)vel * (1.0f / 127.0f);
    if (k == T_CH && t->d[T_OH].on) t->d[T_OH].choke = 1;
}

/* a state-variable filter step: g its tuning, k its damping; the low, band and high outputs */
#define SVF(g, k, s1, s2, x, lo, bp, hi) do { float _a1 = 1.0f / (1.0f + (g) * ((g) + (k))), _v3 = (x) - (s2), _v1 = _a1 * (s1) + (g) * _a1 * _v3, \
    _v2 = (s2) + (g) * _a1 * (s1) + (g) * (g) * _a1 * _v3; (s1) = 2.0f * _v1 - (s1); (s2) = 2.0f * _v2 - (s2); lo = _v2; bp = _v1; hi = (x) - (k) * _v1 - _v2; } while (0)
static float tun(const tops_t *t, float hz) { float f = hz / t->rate; return fm_tanf(3.14159265f * (f > 0.45f ? 0.45f : f)); }

void tops_render(tops_t *t, const tops_set_t *s, float *l, float *r, uint32_t n)
{
    static const float SQ[6] = {2053.0f, 2971.0f, 4139.0f, 5407.0f, 6779.0f, 8423.0f};
    const float dt = 1.0f / t->rate;
    float g1[T_N], g2[T_N], kd[T_N], gl[T_N], gr[T_N], tf[T_N];
    uint32_t i;
    int k, any = 0;
    for (k = 0; k < T_N; k++) {
        const drum_set_t *p = &s->d[k];
        static const float TAU[T_N] = {0.016f, 0.085f, 0.05f, 0.1f, 0.3f, 0.33f, 0.032f};
        static const float F1[T_N] = {7000.0f, 6500.0f, 1300.0f, 1800.0f, 7500.0f, 3500.0f, 6500.0f};
        tf[k] = fm_exp2f((p->tune - 0.5f) * 2.0f);                    /* an octave either way */
        kd[k] = fm_expf(-dt / (TAU[k] * fm_exp2f((p->decay - 0.5f) * 4.0f)));
        g1[k] = tun(t, F1[k] * tf[k]);
        g2[k] = tun(t, k == T_SNARE ? 4500.0f + 7000.0f * t->d[k].vel : 11000.0f);
        gl[k] = p->level * (p->pan < 0.5f ? 1.0f : 2.0f - 2.0f * p->pan);
        gr[k] = p->level * (p->pan > 0.5f ? 1.0f : 2.0f * p->pan);
        any |= t->d[k].on;
    }
    for (i = 0; i < n; i++) {
        float ol = 0.0f, orr = 0.0f, m = 0.0f, lo, bp, hi;
        if (any) {
            for (k = 0; k < 6; k++) { t->sq[k] += SQ[k] * dt; if (t->sq[k] >= 1.0f) t->sq[k] -= 1.0f; m += t->sq[k] < 0.5f ? 1.0f : -1.0f; }
            m *= 1.0f / 6.0f;
        }
        for (k = 0; k < T_N; k++) {
            drum_t *d = &t->d[k];
            float nz, x = 0.0f, a;
            if (!d->on) continue;
            t->rng = t->rng * 1664525u + 1013904223u;
            nz = (float)(int32_t)t->rng * (1.0f / 2147483648.0f);
            switch (k) {
            case T_CH: case T_OH:
                SVF(g1[k], 1.1f, d->f.a1, d->f.a2, nz * 0.9f + m * 0.18f, lo, bp, hi); SVF(g2[k], 1.3f, d->f.b1, d->f.b2, hi, lo, bp, hi); x = lo * 1.75f;   /* (a band, 7 to 11 kHz: above that it is only hiss) */
                a = d->env; d->env *= d->choke ? 0.996f * kd[k] : kd[k]; x *= a * (0.3f + 0.7f * d->vel) * (k == T_CH ? 1.5f : 1.1f); break;
            case T_CLAP: {
                float e = d->t < 0.03f ? fm_expf(-(d->t - 0.01f * (float)(int)(d->t * 100.0f)) / 0.0035f) : d->env;
                if (d->t >= 0.03f) d->env *= kd[k];
                SVF(g1[k], 0.6f, d->f.a1, d->f.a2, nz, lo, bp, hi); SVF(g2[k], 1.2f, d->f.b1, d->f.b2, bp + hi * 0.25f, lo, bp, hi);
                x = fm_tanhf(lo * e * d->vel * 5.5f) * 0.95f;
                d->ph1 += (x - d->ph1) * 0.045f; x -= d->ph1; break; }   /* (and what that adds under 300 Hz taken out again; pushed into the curve it is denser, and never over) */
            case T_SNARE: {
                float f = (1.0f + 0.6f * fm_expf(-d->t / 0.012f)) * tf[k] * dt, tone, et = fm_expf(-d->t / 0.07f);
                d->ph1 += 185.0f * f; if (d->ph1 >= 1.0f) d->ph1 -= 1.0f;
                d->ph2 += 331.0f * f; if (d->ph2 >= 1.0f) d->ph2 -= 1.0f;
                tone = (fm_sin_turns(d->ph1) + 0.6f * fm_sin_turns(d->ph2)) * et * 0.5f;
                SVF(g1[k], 1.0f, d->f.a1, d->f.a2, nz, lo, bp, hi); SVF(g2[k], 1.3f, d->f.b1, d->f.b2, hi, lo, bp, hi);
                x = fm_tanhf((tone + lo * d->env * 0.9f) * d->vel * fm_sqrtf(d->vel) * 2.6f) * 0.95f; d->env *= kd[k]; break; }
            case T_RIDE:
                SVF(g1[k], 0.8f, d->f.a1, d->f.a2, nz * 0.8f + m * 0.1f, lo, bp, hi);
                x = (bp + hi * 0.4f) * d->env * (1.0f + 1.5f * fm_expf(-d->t / 0.004f)) * (0.3f + 0.7f * d->vel) * 0.55f; d->env *= kd[k]; break;
            case T_CRASH: {
                float gs = tun(t, 6000.0f + 8000.0f * d->env);
                SVF(g1[k], 1.2f, d->f.a1, d->f.a2, nz, lo, bp, hi); SVF(gs, 1.3f, d->f.b1, d->f.b2, hi, lo, bp, hi);
                x = lo * d->env * (0.4f + 0.6f * d->vel) * 0.6f; d->env *= kd[k]; break; }
            default:                                                 /* the shaker: a soft start, a short end */
                SVF(g1[k], 0.7f, d->f.a1, d->f.a2, nz, lo, bp, hi);
                a = d->t < 0.012f ? d->t * (1.0f / 0.012f) : d->env; if (d->t >= 0.012f) d->env *= kd[k];
                x = (bp + hi * 0.3f) * a * d->vel * 0.9f; break;
            }
            d->t += dt;
            if (d->env < 0.00002f) d->on = 0;
            ol += x * gl[k]; orr += x * gr[k];
        }
        l[i] = ol; r[i] = orr;
    }
}
