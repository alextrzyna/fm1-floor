/* SPDX-License-Identifier: MPL-2.0 */
/* FLOOR's kick: a sine whose pitch falls onto a tuned note (a slow fall: the punch; a fast one: the click's zap),
 * a noise click, drive, and a tail. Plain float C, no platform calls. */
#pragma once
#include <stdint.h>
typedef struct {
    float tune;                          /* the tail's MIDI note (33: A1) */
    float punch, click, drive, tail, level;   /* 0..1 */
} kick_set_t;
typedef struct {
    float rate, ph, t, vel;
    float ep, ec, ea, en;                /* the punch's, click's, level's and noise's decays, running */
    float last, xfade, xfrom;            /* struck again while it rings: the old sound is let go over 1.5 ms */
    float nz;                            /* the noise's last value (its high-pass) */
    uint32_t rng;
    int on;
} kick_t;
void kick_defaults(kick_set_t *s);
void kick_init(kick_t *k, float rate);
void kick_trig(kick_t *k, float vel);    /* vel 0..1 */
void kick_render(kick_t *k, const kick_set_t *s, float *out, uint32_t n);   /* writes n frames (zeros when idle) */
