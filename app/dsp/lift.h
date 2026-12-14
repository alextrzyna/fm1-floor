/* SPDX-License-Identifier: MPL-2.0 */
/* FLOOR's lift: the things between sections. The note picks the gesture: 60 a noise riser, 62 a tone riser, 64 a
 * downlifter, 65 an impact, 67 a reverse crash. A gesture takes LENGTH beats at the tempo it is given to get from one
 * end to the other; letting the key go ends it at once (the gap before a drop). The impact plays out by itself. */
#pragma once
#include <stdint.h>
enum { G_NOISE, G_TONE, G_DOWN, G_IMPACT, G_REV, G_N };
typedef struct { float beats, tune, level; } lift_set_t;   /* length in beats; the tone riser's first note (MIDI); 0..1 */
typedef struct { int on, held; float p, t, vel, gain; float s[8]; float ph[3]; } gest_t;
typedef struct { float rate; gest_t g[G_N]; uint32_t rng; } lift_t;
void lift_defaults(lift_set_t *s);
void lift_init(lift_t *t, float rate);
void lift_on(lift_t *t, int note, int vel);
void lift_off(lift_t *t, int note);
void lift_all_off(lift_t *t);
void lift_render(lift_t *t, const lift_set_t *s, float bpm, float *l, float *r, uint32_t n);
