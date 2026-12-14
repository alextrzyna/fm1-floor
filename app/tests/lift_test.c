/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Alex Trzyna */
/* FLOOR's lift: risers, a downlifter, an impact, a reverse crash. */
#include "ears.h"
#include "lift.h"
#include "floor.h"
#define N 262144
static float L[N], R[N], S[N];           /* (S: a side nobody reads) */
static lift_t t; static lift_set_t ts;
static void go(int note, double beats) { lift_init(&t, RATE); lift_defaults(&ts); ts.beats = (float)beats; lift_on(&t, note, 110); lift_render(&t, &ts, 138.0f, L, R, N); }
int main(void)
{
    static floor_t f; int i; const double beat = 60.0 / 138;
    go(60, 8);                                    /* the noise riser over 8 beats (3.48 s) */
    printf("     (noise riser: centre %.0f Hz at a tenth, %.0f Hz at nine tenths; %.1f dB to %.1f dB)\n", centroid(L + at(0.8 * beat)), centroid(L + at(7.2 * beat)), rms_db(L + at(0.8 * beat), 8192), rms_db(L + at(7.2 * beat), 8192));
    check(centroid(L + at(7.2 * beat)) > 2.5 * centroid(L + at(0.8 * beat)), "the noise riser climbs: its weight is more than 2.5 times higher near the end");
    check(rms_db(L + at(7.2 * beat), 8192) - rms_db(L + at(0.8 * beat), 8192) > 8, "and grows louder (more than 8 dB)");
    check(band_db(L + at(4 * beat), 20, 150) < band_db(L + at(4 * beat), 150, 16000) - 30, "it leaves the low end alone (30 dB down under 150 Hz)");
    { double c = 0, a = 0, b = 0; for (i = at(6 * beat); i < at(6 * beat) + 8192; i++) { c += L[i] * R[i]; a += L[i] * L[i]; b += R[i] * R[i]; } check(c / sqrt(a * b) < 0.6, "it is wide: the two speakers differ"); }
    { float pk = 0; for (i = 0; i < at(8 * beat); i++) if (fabsf(L[i]) > pk) pk = fabsf(L[i]); check(pk < 0.9f && pk > 0.1f, "its loudest moment is between 0.1 and 0.9 of full scale"); }
    lift_init(&t, RATE); lift_defaults(&ts); ts.beats = 8; lift_on(&t, 60, 110); lift_render(&t, &ts, 138.0f, L, R, at(6 * beat)); lift_off(&t, 60); lift_render(&t, &ts, 138.0f, L, R, 8192);
    check(rms_db(L + at(0.06), 2048) < -66, "the key let go: silent within 60 ms (the gap before a drop)");
    go(60, 4); { double c4 = centroid(L + at(3.4 * beat)); go(60, 8); check(c4 > 1.8 * centroid(L + at(3.4 * beat)), "LENGTH in beats: half the length gets there in half the time"); }
    go(62, 8); spectrum(L + at(1 * beat)); { int k, b1 = 1, b2 = 1; for (k = 2; k < EN / 2; k++) if (e_mag[k] > e_mag[b1]) b1 = k; spectrum(L + at(7 * beat)); for (k = 2; k < EN / 2; k++) if (e_mag[k] > e_mag[b2]) b2 = k;
      printf("     (tone riser: %.0f Hz early, %.0f Hz late)\n", b1 * RATE / EN, b2 * RATE / EN); check(b2 > 2.2 * b1 && b2 < 6 * b1, "the tone riser's pitch rises by more than an octave, at most two and a half"); }
    go(64, 8); check(centroid(L + at(0.8 * beat)) > 2.5 * centroid(L + at(7.0 * beat)) && rms_db(L + at(0.5 * beat), 8192) > rms_db(L + at(7.0 * beat), 8192) + 8, "the downlifter falls and fades");
    go(65, 8); printf("     (impact: under 120 Hz %.1f dB in its first 0.19 s; %.1f dB overall at 1 s)\n", band_db(L, 25, 120), rms_db(L + at(1.0), 8192));
    check(band_db(L, 25, 120) > -30 && rms_db(L + at(4.5), 4096) < -66 && rms_db(L + at(1.0), 8192) > -60, "the impact: a low thud, a tail that is still there after a second and gone by 4.5 s");
    go(67, 8); check(rms_db(L + at(7.5 * beat), 4096) - rms_db(L + at(2 * beat), 4096) > 15 && centroid(L + at(7 * beat)) > 4000, "the reverse crash swells (15 dB) and is bright");
    { int ok = 1, n; lift_init(&t, RATE); lift_defaults(&ts); ts.beats = 1; for (n = 55; n < 72; n++) lift_on(&t, n, 127); lift_render(&t, &ts, 300.0f, L, R, 65536); for (i = 0; i < 65536; i++) if (!isfinite(L[i]) || fabsf(L[i]) > 4.0f) ok = 0; check(ok, "every gesture at once, fast: finite, bounded"); }
    floor_init(&f, RATE); floor_midi(&f, 0x93, 60, 110); floor_render(&f, L, R, at(3.0)); check(rms_db(L + at(2.5), 4096) > -50, "channel 4, note 60: the riser plays in the engine");
    floor_init(&f, RATE); floor_midi(&f, 0xB9, 7, 0); floor_midi(&f, 0x93, 60, 110); floor_render(&f, L, R, at(3.0)); floor_render(&f, L, R, at(0.03));   /* (the kick turned down) */
    { static float K[4096], K2[4096]; floor_init(&f, RATE); floor_midi(&f, 0xB9, 7, 0); floor_midi(&f, 0x93, 60, 110); floor_render(&f, K, K2, at(3.0) > 4096 ? 0 : 0); floor_render(&f, R, S, at(3.0)); floor_midi(&f, 0x99, 36, 127); floor_render(&f, K, K2, at(0.03));
      printf("     (the riser as a kick hits: %.1f dB down)\n", rms_db(L + at(0.01), 512) - rms_db(K + at(0.01), 512));
      check(rms_db(L + at(0.01), 512) - rms_db(K + at(0.01), 512) > 2.5, "the kick pumps the lift a little (more than 2.5 dB)"); }
    printf(fails ? "lift_test: %d FAILED\n" : "lift_test: all ok\n", fails);
    return fails != 0;
}
