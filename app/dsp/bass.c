/* SPDX-License-Identifier: MPL-2.0 */
#include "bass.h"
#include "fastmath.h"

void bass_defaults(bass_set_t *s)
{
    s->cutoff = 0.36f; s->reso = 0.25f; s->env = 0.7f; s->decay = 0.35f; s->drive = 0.4f;
    s->sub = 0.75f; s->mix = 0.3f; s->glide = 0.0f; s->level = 0.7f; s->release = 0.1f;
}
void bass_init(bass_t *b, float rate)
{
    b->rate = rate; b->held = 0; b->gate = 0; b->pitch = b->target = 45.0f; b->vel = 0.0f;
    b->ph = b->phsub = 0.0f; b->aenv = b->fenv = 0.0f; b->s1 = b->s2 = b->t1 = b->t2 = 0.0f;
}
void bass_on(bass_t *b, int note, int vel)
{
    int i, legato = b->held > 0;
    for (i = 0; i < b->held; i++) if (b->stack[i] == note) { for (; i + 1 < b->held; i++) b->stack[i] = b->stack[i + 1]; b->held--; break; }
    if (b->held == 8) { for (i = 0; i < 7; i++) b->stack[i] = b->stack[i + 1]; b->held = 7; }
    b->stack[b->held++] = (uint8_t)note;
    b->target = (float)note;
    if (!legato) {                           /* a new note: from the top of the wave, the envelopes from the start */
        b->pitch = b->target; b->ph = 0.5f; b->phsub = 0.0f; b->fenv = 1.0f; b->gate = 1;
        b->vel = (float)vel * (1.0f / 127.0f);
    }
}
void bass_off(bass_t *b, int note)
{
    int i;
    for (i = 0; i < b->held; i++) if (b->stack[i] == note) { for (; i + 1 < b->held; i++) b->stack[i] = b->stack[i + 1]; b->held--; break; }
    if (b->held) b->target = (float)b->stack[b->held - 1]; else b->gate = 0;
}
void bass_all_off(bass_t *b) { b->held = 0; b->gate = 0; }
int bass_note(const bass_t *b) { return b->held ? b->stack[b->held - 1] : -1; }
float bass_hz(const bass_t *b) { return 440.0f * fm_exp2f((b->pitch - 69.0f) * (1.0f / 12.0f)); }

static inline float blep(float t, float dt)  /* the correction at a wave's step */
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
void bass_render(bass_t *b, const bass_set_t *s, float *sub, float *out, uint32_t n)
{
    const float dt = 1.0f / b->rate;
    const float kg = s->glide > 0.0f ? 1.0f - fm_expf(-dt / (0.004f + 0.25f * s->glide * s->glide)) : 1.0f;
    const float kf = fm_expf(-dt / (0.02f + 0.6f * s->decay * s->decay));
    const float ku = 1.0f - fm_expf(-dt / 0.0015f), kr = fm_expf(-dt / (0.004f + 0.3f * s->release));
    const float g = 1.0f + 4.0f * s->drive, gn = 1.0f / fm_tanhf(g), k2 = 1.0f / (0.7f + 5.0f * s->reso);
    uint32_t i;
    for (i = 0; i < n; i++) {
        float hz, inc, saw, sq, x, fc, gg, a1, a2, a3, b1, b2, b3, v1, v2, v3, p2;
        b->pitch += (b->target - b->pitch) * kg;
        hz = 440.0f * fm_exp2f((b->pitch - 69.0f) * (1.0f / 12.0f));
        inc = hz * dt; if (inc > 0.45f) inc = 0.45f;
        if (b->gate) b->aenv += (1.0f - b->aenv) * ku; else b->aenv *= kr;
        b->fenv *= kf;
        saw = 2.0f * b->ph - 1.0f - blep(b->ph, inc);
        p2 = b->ph + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
        sq = (b->ph < 0.5f ? 1.0f : -1.0f) + blep(b->ph, inc) - blep(p2, inc);
        x = saw * (1.0f - s->mix) + sq * s->mix * 0.8f;
        /* The saw's fundamental and the square's are opposed, so their mix decided how much low end this layer had
         * (at 0.6 it cancelled the sub). The sub carries the low end: hold this layer's fundamental where it is at
         * the default mix of 0.3, whatever the mix. */
        x -= 1.656f * (s->mix - 0.3f) * fm_sin_turns(b->ph);
        x = fm_tanhf(x * g) * gn;
        fc = 40.0f * fm_exp2f(s->cutoff * 7.0f + b->fenv * s->env * 5.0f) * dt; if (fc > 0.42f) fc = 0.42f;
        gg = fm_tanf(3.14159265f * fc);
        a1 = 1.0f / (1.0f + gg * (gg + 1.41421f)); a2 = gg * a1; a3 = gg * a2;
        b1 = 1.0f / (1.0f + gg * (gg + k2)); b2 = gg * b1; b3 = gg * b2;
        v3 = x - b->s2; v1 = a1 * b->s1 + a2 * v3; v2 = b->s2 + a2 * b->s1 + a3 * v3; b->s1 = 2.0f * v1 - b->s1; b->s2 = 2.0f * v2 - b->s2;
        v3 = v2 - b->t2; v1 = b1 * b->t1 + b2 * v3; v2 = b->t2 + b2 * b->t1 + b3 * v3; b->t1 = 2.0f * v1 - b->t1; b->t2 = 2.0f * v2 - b->t2;
        x = b->aenv * b->vel * s->level;
        out[i] = v2 * 0.6f * x;
        sub[i] = fm_sin_turns(b->phsub) * s->sub * 0.7f * x;
        b->ph += inc; if (b->ph >= 1.0f) b->ph -= 1.0f;
        b->phsub += inc; if (b->phsub >= 1.0f) b->phsub -= 1.0f;
    }
}
