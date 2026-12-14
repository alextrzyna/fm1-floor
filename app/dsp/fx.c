/* SPDX-License-Identifier: MPL-2.0 */
#include "fx.h"
#include "fastmath.h"

static const uint16_t LEN[FX_LINES] = {1103, 1327, 1559, 1801, 2063, 2311, 2591, 2861}, APLEN[2] = {229, 557};
void fx_init(fx_t *x, float rate)
{
    uint32_t i, k;
    x->rate = rate;
    for (i = 0; i < FX_LINES; i++) { for (k = 0; k < FX_LINE; k++) x->line[i][k] = 0.0f; x->pos[i] = 0; x->damp[i] = 0.0f; }
    for (i = 0; i < 2; i++) { for (k = 0; k < 600; k++) x->ap[i][k] = 0.0f; x->appos[i] = 0; }
    for (k = 0; k < FX_DELAY; k++) x->dl[k] = x->dr[k] = 0;
    x->dw = 0; x->dlp_l = x->dlp_r = 0.0f; x->size = 0.55f; x->feedback = 0.45f; x->div = 3;
}
void fx_render(fx_t *x, float bpm, float *rl, float *rr, float *dl, float *dr, uint32_t n)
{
    const float rt = 0.5f + 3.2f * x->size * x->size;                 /* seconds to fall 60 dB */
    float g[FX_LINES];
    uint32_t i, k, dn = (uint32_t)(x->rate * 60.0f / (bpm < 30.0f ? 30.0f : bpm) * 0.25f * (float)x->div);
    if (dn < 64u) dn = 64u;
    if (dn > FX_DELAY - 1u) dn = FX_DELAY - 1u;
    for (k = 0; k < FX_LINES; k++) g[k] = fm_exp2f(-9.966f * (float)LEN[k] / (rt * x->rate));   /* 10^(-3 len / (rt rate)) */
    for (i = 0; i < n; i++) {
        float in = (rl[i] + rr[i]) * 0.5f, o[FX_LINES], sum = 0.0f, a, b, el, er;
        for (k = 0; k < 2; k++) {                                     /* the diffusers: the input smeared before the lines */
            float d = x->ap[k][x->appos[k]], y = d - 0.6f * in;
            x->ap[k][x->appos[k]] = in + 0.6f * y; if (++x->appos[k] >= APLEN[k]) x->appos[k] = 0; in = y;
        }
        for (k = 0; k < FX_LINES; k++) { o[k] = x->line[k][x->pos[k]]; sum += o[k]; }
        sum *= 2.0f / FX_LINES;
        for (k = 0; k < FX_LINES; k++) {
            float y = (o[k] - sum) * g[k];
            x->damp[k] += (y - x->damp[k]) * 0.55f;                   /* the highs die first */
            x->line[k][x->pos[k]] = x->damp[k] + in * 0.5f + 1e-20f;
            if (++x->pos[k] >= LEN[k]) x->pos[k] = 0;
        }
        a = (o[0] - o[2] + o[4] - o[6]) * 0.8f; b = (o[1] - o[3] + o[5] - o[7]) * 0.8f;
        rl[i] = a; rr[i] = b;
        {                                                            /* the delay: left, then right, then left */
            uint32_t rp = x->dw >= dn ? x->dw - dn : x->dw + FX_DELAY - dn;
            el = (float)x->dl[rp] * (1.0f / 32768.0f); er = (float)x->dr[rp] * (1.0f / 32768.0f);
            x->dlp_l += (er - x->dlp_l) * 0.35f; x->dlp_r += (el - x->dlp_r) * 0.35f;
            a = (dl[i] + dr[i]) * 0.5f + x->dlp_l * x->feedback * 0.9f; b = x->dlp_r * x->feedback * 0.9f;
            a = fm_clampf(a, -0.999f, 0.999f); b = fm_clampf(b, -0.999f, 0.999f);
            x->dl[x->dw] = (int16_t)(a * 32767.0f); x->dr[x->dw] = (int16_t)(b * 32767.0f);
            if (++x->dw >= FX_DELAY) x->dw = 0;
            dl[i] = el; dr[i] = er;
        }
    }
}
