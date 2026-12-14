/* SPDX-License-Identifier: MPL-2.0 */
/* FLOOR's bass: one note at a time (the newest key held), a saw and a square through a 24 dB filter with its own
 * envelope and drive, and a clean sine under them added after the filter. The waves restart at each new note, so
 * every note lands the same way; a key pressed while another is held glides and does not restart. */
#pragma once
#include <stdint.h>
typedef struct { float cutoff, reso, env, decay, drive, sub, mix, glide, level, release; } bass_set_t;   /* 0..1 */
typedef struct {
    float rate;
    uint8_t stack[8]; int held;          /* the keys down, oldest first */
    int gate;
    float pitch, target, vel;            /* MIDI notes */
    float ph, phsub;
    float aenv, fenv;
    float s1, s2, t1, t2;                /* the filter's two stages */
} bass_t;
void bass_defaults(bass_set_t *s);
void bass_init(bass_t *b, float rate);
void bass_on(bass_t *b, int note, int vel);
void bass_off(bass_t *b, int note);
void bass_all_off(bass_t *b);
int bass_note(const bass_t *b);          /* the key sounding, -1 none */
float bass_hz(const bass_t *b);
void bass_render(bass_t *b, const bass_set_t *s, float *sub, float *out, uint32_t n);   /* the sine, and the rest, apart */
