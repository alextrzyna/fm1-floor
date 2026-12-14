/* SPDX-License-Identifier: MPL-2.0 */
#include "poly.h"
#include "fastmath.h"

void poly_pad(poly_set_t *s)
{
    s->attack = 0.5f; s->decay = 0.6f; s->sustain = 0.8f; s->release = 0.5f; s->cutoff = 0.52f; s->reso = 0.1f;
    s->env = 0.15f; s->fdecay = 0.6f; s->detune = 0.4f; s->width = 0.9f; s->track = 0.4f; s->level = 0.5f;
}
void poly_pluck(poly_set_t *s)
{
    s->attack = 0.0f; s->decay = 0.36f; s->sustain = 0.0f; s->release = 0.3f; s->cutoff = 0.3f; s->reso = 0.25f;
    s->env = 0.8f; s->fdecay = 0.3f; s->detune = 0.18f; s->width = 0.5f; s->track = 0.5f; s->level = 0.6f;
}
void poly_init(poly_t *p, float rate)
{
    int i, k;
    p->rate = rate; p->clock = 0;
    for (i = 0; i < POLY_N; i++) { pvoice_t *v = &p->v[i]; v->on = v->gate = v->stage = 0; v->note = -1; v->age = 0; v->vel = v->aenv = v->fenv = 0.0f;
        for (k = 0; k < 3; k++) { float ph = 0.37f * (float)(k + i); v->ph[k] = ph - (float)(int)ph; }   /* (a phase is 0..1: outside it the saw's corner correction blows up) */ v->l1 = v->l2 = v->r1 = v->r2 = 0.0f; }
}
void poly_on(poly_t *p, int note, int vel)
{
    int i, pick = -1;
    for (i = 0; i < POLY_N; i++) if (p->v[i].on && p->v[i].note == note) pick = i;       /* the same key again: the same voice */
    if (pick < 0) for (i = 0; i < POLY_N; i++) if (!p->v[i].on) { pick = i; break; }
    if (pick < 0) { pick = 0; for (i = 1; i < POLY_N; i++) if (p->v[i].age < p->v[pick].age) pick = i; }   /* none free: the oldest */
    { pvoice_t *v = &p->v[pick]; v->on = v->gate = 1; v->stage = 0; v->note = note; v->age = ++p->clock; v->vel = (float)vel * (1.0f / 127.0f); v->fenv = 1.0f; }
}
void poly_off(poly_t *p, int note) { int i; for (i = 0; i < POLY_N; i++) if (p->v[i].on && p->v[i].note == note) p->v[i].gate = 0; }
void poly_all_off(poly_t *p) { int i; for (i = 0; i < POLY_N; i++) p->v[i].gate = 0; }
int poly_count(const poly_t *p) { int i, c = 0; for (i = 0; i < POLY_N; i++) c += p->v[i].on; return c; }
int poly_has(const poly_t *p, int note) { int i; for (i = 0; i < POLY_N; i++) if (p->v[i].on && p->v[i].note == note) return 1; return 0; }

static inline float blep(float t, float dt) { if (t < dt) { t /= dt; return t + t - t * t - 1.0f; } if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; } return 0.0f; }

void poly_render(poly_t *p, const poly_set_t *s, float *l, float *r, uint32_t n)
{
    const float dt = 1.0f / p->rate;
    const float up = dt / (0.001f + 1.5f * s->attack * s->attack);
    const float kd = fm_expf(-dt / (0.02f + 1.2f * s->decay * s->decay)), kr = fm_expf(-dt / (0.01f + 1.2f * s->release * s->release));
    const float kf = fm_expf(-dt / (0.02f + 2.0f * s->fdecay * s->fdecay)), kq = 1.0f / (0.6f + 5.0f * s->reso);
    const float det = 0.012f * s->detune, w = s->width;
    uint32_t i;
    int k;
    for (i = 0; i < n; i++) l[i] = r[i] = 0.0f;
    for (k = 0; k < POLY_N; k++) {
        pvoice_t *v = &p->v[k];
        float hz, inc[3], base, gsave = 0.0f, asave = 1.0f;
        if (!v->on) continue;
        hz = 440.0f * fm_exp2f((float)(v->note - 69) * (1.0f / 12.0f));
        inc[0] = hz * dt; inc[1] = hz * (1.0f + det) * dt; inc[2] = hz * (1.0f - det * 0.93f) * dt;
        if (inc[1] > 0.45f) inc[0] = inc[1] = inc[2] = 0.45f;
        base = s->cutoff * 7.5f + (float)(v->note - 60) * (1.0f / 12.0f) * s->track;
        for (i = 0; i < n; i++) {
            float a = 2.0f * v->ph[0] - 1.0f - blep(v->ph[0], inc[0]), b = 2.0f * v->ph[1] - 1.0f - blep(v->ph[1], inc[1]), c = 2.0f * v->ph[2] - 1.0f - blep(v->ph[2], inc[2]);
            float xl = a * 0.7f + b * (0.5f + 0.5f * w) + c * (0.5f - 0.5f * w), xr = a * 0.7f + b * (0.5f - 0.5f * w) + c * (0.5f + 0.5f * w), g, a1, v1, v2, v3, amp;
            int o;
            for (o = 0; o < 3; o++) { v->ph[o] += inc[o]; if (v->ph[o] >= 1.0f) v->ph[o] -= 1.0f; }
            if (!v->gate) v->aenv *= kr;
            else if (v->stage == 0) { v->aenv += up; if (v->aenv >= 1.0f) { v->aenv = 1.0f; v->stage = 1; } }
            else v->aenv = s->sustain + (v->aenv - s->sustain) * kd;
            v->fenv *= kf;
            if ((i & 7u) == 0u) {                                      /* the filter's tuning, 5500 times a second */
                float fc = 60.0f * fm_exp2f(base + v->fenv * s->env * 5.0f) * dt;
                gsave = fm_tanf(3.14159265f * (fc > 0.42f ? 0.42f : fc)); asave = 1.0f / (1.0f + gsave * (gsave + kq));
            }
            g = gsave; a1 = asave;
            v3 = xl - v->l2; v1 = a1 * v->l1 + g * a1 * v3; v2 = v->l2 + g * a1 * v->l1 + g * g * a1 * v3; v->l1 = 2.0f * v1 - v->l1; v->l2 = 2.0f * v2 - v->l2; xl = v2;
            v3 = xr - v->r2; v1 = a1 * v->r1 + g * a1 * v3; v2 = v->r2 + g * a1 * v->r1 + g * g * a1 * v3; v->r1 = 2.0f * v1 - v->r1; v->r2 = 2.0f * v2 - v->r2; xr = v2;
            amp = v->aenv * (0.35f + 0.65f * v->vel) * s->level * 0.45f;
            l[i] += xl * amp; r[i] += xr * amp;
        }
        if (!v->gate && v->aenv < 0.00003f) { v->on = 0; v->note = -1; }
        if (v->gate && v->stage == 1 && s->sustain <= 0.0f && v->aenv < 0.00003f) { v->on = 0; v->note = -1; }
    }
}
