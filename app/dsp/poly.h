/* SPDX-License-Identifier: MPL-2.0 */
/* FLOOR's six-note engine, used twice: the pad and the pluck are two settings of it. A note is three saws (the
 * middle one in the middle, the other two detuned and out to the sides) through a filter with its own envelope. */
#pragma once
#include <stdint.h>
#define POLY_N 6
typedef struct { float attack, decay, sustain, release, cutoff, reso, env, fdecay, detune, width, track, level; } poly_set_t;   /* 0..1 */
typedef struct { int on, gate, note, stage; uint32_t age; float vel, aenv, fenv, ph[3], l1, l2, r1, r2; } pvoice_t;
typedef struct { float rate; uint32_t clock; pvoice_t v[POLY_N]; } poly_t;
void poly_pad(poly_set_t *s);            /* the two settings' defaults */
void poly_pluck(poly_set_t *s);
void poly_init(poly_t *p, float rate);
void poly_on(poly_t *p, int note, int vel);
void poly_off(poly_t *p, int note);
void poly_all_off(poly_t *p);
int poly_count(const poly_t *p);         /* notes sounding */
int poly_has(const poly_t *p, int note);
void poly_render(poly_t *p, const poly_set_t *s, float *l, float *r, uint32_t n);
