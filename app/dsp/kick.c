/* SPDX-License-Identifier: MPL-2.0 */
#include "kick.h"
#include "fastmath.h"

void kick_defaults(kick_set_t *s) { s->tune = 33.0f; s->punch = 0.6f; s->click = 0.4f; s->drive = 0.35f; s->tail = 0.35f; s->level = 0.8f; }
void kick_init(kick_t *k, float rate)
{
    k->rate = rate; k->ph = k->t = k->vel = 0.0f; k->ep = k->ec = k->ea = k->en = 0.0f;
    k->last = k->xfade = k->xfrom = k->nz = 0.0f; k->rng = 12345u; k->on = 0;
}
void kick_trig(kick_t *k, float vel)
{
    k->xfrom = k->last; k->xfade = k->on ? 1.0f : 0.0f;
    k->ph = 0.0f; k->t = 0.0f; k->vel = vel; k->ep = k->ec = k->ea = k->en = 1.0f; k->on = 1;
}
void kick_render(kick_t *k, const kick_set_t *s, float *out, uint32_t n)
{
    const float dt = 1.0f / k->rate;
    const float f0 = 440.0f * fm_exp2f((fm_clampf(s->tune, 12.0f, 60.0f) - 69.0f) * (1.0f / 12.0f));
    const float P = 1.2f + 2.4f * s->punch, C = 3.0f * s->click;       /* octaves above the tail at the start */
    const float kp = fm_expf(-dt / 0.020f), kc = fm_expf(-dt / 0.0022f), kn = fm_expf(-dt / 0.0012f);
    const float ka = fm_expf(-dt / (0.03f + 0.3f * s->tail * s->tail)), kx = fm_expf(-dt / 0.0005f);
    const float g = 1.0f + 5.0f * s->drive, gn = 1.0f / fm_tanhf(g), hold = 0.028f;
    uint32_t i;
    for (i = 0; i < n; i++) {
        float x = 0.0f;
        if (k->on) {
            float f = f0 * fm_exp2f(P * k->ep + C * k->ec), amp, nz;
            k->ph += f * dt; if (k->ph >= 1.0f) k->ph -= 1.0f;
            amp = k->t < 0.0004f ? k->t * 2500.0f : 1.0f;
            if (k->t >= hold) { k->ea *= ka; amp *= k->ea; }
            k->rng = k->rng * 1664525u + 1013904223u;
            nz = (float)(int32_t)k->rng * (1.0f / 2147483648.0f);
            x = fm_sin_turns(k->ph) * amp + (nz - k->nz) * 0.35f * s->click * k->en;
            k->nz = nz;
            x = fm_tanhf(x * g) * gn * k->vel * s->level;
            k->ep *= kp; k->ec *= kc; k->en *= kn; k->t += dt;
            if (k->ea < 0.00003f) k->on = 0;
        }
        if (k->xfade > 0.0001f) { x = x * (1.0f - k->xfade) + k->xfrom * k->xfade; k->xfade *= kx; }
        out[i] = k->last = x;
    }
}
