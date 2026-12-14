/* SPDX-License-Identifier: MPL-2.0 */
/* FLOOR's tops: closed and open hat, clap, snare, ride, crash, shaker. All made from noise (and, in the hats and the
 * ride, a little of a cluster of six square waves no two of which agree): nothing here rings on a pitch.
 * Notes: 42/44 closed hat (chokes the open one), 46 open hat, 39 clap, 38/40 snare, 51 ride, 49 crash, 70 shaker.
 * Controls, a drum at a time: CC 12 picks the drum by its note, then 13 TUNE, 14 DECAY, 15 LEVEL, 16 PAN. */
#pragma once
#include <stdint.h>
enum { T_CH, T_OH, T_CLAP, T_SNARE, T_RIDE, T_CRASH, T_SHAKER, T_N };
typedef struct { float tune, decay, level, pan; } drum_set_t;       /* 0..1; tune and decay 0.5 in the middle */
typedef struct { drum_set_t d[T_N]; int sel; } tops_set_t;
typedef struct { float a1, a2, b1, b2; } tsvf_t;                     /* two filters' memories */
typedef struct { int on, choke; float t, vel, env, ph1, ph2; tsvf_t f; } drum_t;
typedef struct { float rate; drum_t d[T_N]; uint32_t rng; float sq[6]; } tops_t;
void tops_defaults(tops_set_t *s);
void tops_init(tops_t *t, float rate);
void tops_cc(tops_set_t *s, int cc, int value);
void tops_on(tops_t *t, const tops_set_t *s, int note, int vel);
void tops_render(tops_t *t, const tops_set_t *s, float *l, float *r, uint32_t n);   /* writes n frames */
