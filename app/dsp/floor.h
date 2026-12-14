/* SPDX-License-Identifier: MPL-2.0 */
/* FLOOR: the parts, the pump and the mix, played by MIDI. Plain float C, no platform calls.
 * Channel 1 the bass, channel 10 the kick (note 36; 35 a softer one). CCs so far:
 *   channel 10: 20 TUNE (the tail's note, 24..48), 21 PUNCH, 22 CLICK, 23 DRIVE, 24 TAIL, 7 LEVEL, 86 PUMP TIME
 *   channel 1:  74 CUTOFF, 71 RESONANCE, 24 FILTER ENV, 75 DECAY, 23 DRIVE, 25 SUB, 26 SQUARE MIX, 5 GLIDE,
 *               7 LEVEL, 72 RELEASE, 85 PUMP DEPTH
 *   channel 10 also: the tops (tops.h: notes, and CC 12 then 13..16), 87 TEMPO (60 + value, when there is no clock)
 *   channel 4:  the lift (lift.h): 20 LENGTH in beats, 21 TUNE (the tone riser's first note), 7 LEVEL, 85 PUMP DEPTH
 *   channel 2 the pad, channel 3 the pluck (poly.h): 73 ATTACK, 75 DECAY, 70 SUSTAIN, 72 RELEASE, 74 CUTOFF,
 *               71 RESONANCE, 24 FILTER ENV, 25 FILTER DECAY, 26 DETUNE, 27 WIDTH, 28 KEY TRACK, 7 LEVEL, 85 PUMP DEPTH
 *   every channel: 91 REVERB SEND, 94 DELAY SEND (channel 10: the tops'); channel 10: 11 TOPS LEVEL (all of them; 102 is as set), 88 REVERB SIZE, 89 DELAY
 *               REPEATS, 90 DELAY TIME in sixteenths (1..8)
 *   any channel: 120, 123 all notes off */
#pragma once
#include <stdint.h>
#include "kick.h"
#include "bass.h"
#include "tops.h"
#include "lift.h"
#include "poly.h"
#include "fx.h"
#define FLOOR_CHUNK 64u
typedef struct {
    float rate;
    kick_t kick; kick_set_t ks;
    bass_t bass; bass_set_t bs;
    tops_t tops; tops_set_t ts;
    lift_t lift; lift_set_t ls;
    poly_t pad, pluck; poly_set_t pads, plucks;
    float pad_pump, pad_g, pluck_pump, pluck_g;
    float rev[6], del[6];                /* each part's sends: kick, bass, tops, lift, pad, pluck */
    float meter[6];                      /* for the screen: kick, bass, tops, pad, pluck, lift, each 0..1, falling back in ~0.12 s */
    float tops_level;                    /* all the tops together, 1 = as set */
    float side1, side2;                  /* the low end of the difference between the speakers (taken out) */
    fx_t fx;
    float bpm, lift_pump, lift_g;        /* the tempo (the app sets it from a clock, or CC 87); the lift's pump */
    float pump_t, pump_v;                /* seconds since the last kick, and how hard it was */
    float pump_time, bass_pump, bass_g;  /* 0..1; the bass's gain under the pump now */
    float lim, lim_min;
    /* two cores: the lift, the pad and the pluck may be rendered by another core while this one does the drums and
     * the bass. fork hands side(arg) over (1: taken); join waits for it (0: done). Without them, or when either says
     * no, this core does it all: the sound is the same either way */
    int (*fork)(void (*side)(uint32_t), uint32_t arg);
    int (*join)(void);
    float sl[6][FLOOR_CHUNK];            /* the side's output: lift l r, pad l r, pluck l r */
} floor_t;
void floor_init(floor_t *f, float rate);
float floor_meter(const floor_t *f, int part);
float floor_kick_age(const floor_t *f);   /* seconds since the last kick */
void floor_tempo(floor_t *f, float bpm);   /* from a MIDI clock */
int floor_get(const floor_t *f, uint32_t ch, uint32_t cc);   /* a control's value now, 0..127 as floor_midi takes it; -1: no such control */
void floor_midi(floor_t *f, uint32_t status, uint32_t d1, uint32_t d2);
void floor_render(floor_t *f, float *l, float *r, uint32_t n);
float floor_limit_min(const floor_t *f); /* the limiter's lowest gain since floor_init */
