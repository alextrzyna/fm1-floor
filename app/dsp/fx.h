/* SPDX-License-Identifier: MPL-2.0 */
/* FLOOR's two sends: a reverb (eight delay lines feeding one another, two diffusers in front) and a ping-pong delay
 * locked to the tempo. Each takes what the parts send it and gives back only its own sound. */
#pragma once
#include <stdint.h>
#define FX_LINES 8
#define FX_LINE 3072                     /* frames a reverb line holds (the longest is 2861) */
#define FX_DELAY 36000                   /* frames a delay line holds: 0.81 s */
typedef struct {
    float rate;
    float line[FX_LINES][FX_LINE]; uint32_t pos[FX_LINES]; float damp[FX_LINES];
    float ap[2][600]; uint32_t appos[2];
    int16_t dl[FX_DELAY], dr[FX_DELAY]; uint32_t dw; float dlp_l, dlp_r;
    float size, feedback; int div;       /* the reverb's size 0..1; the delay's repeats 0..1, its time in sixteenths (1..8) */
} fx_t;
void fx_init(fx_t *x, float rate);
/* rl, rr: the reverb's input in, its output out; dl, dr the same for the delay */
void fx_render(fx_t *x, float bpm, float *rl, float *rr, float *dl, float *dr, uint32_t n);
