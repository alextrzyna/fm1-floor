/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Alex Trzyna */
/* FLOOR's tops: hats, clap, snare, ride, crash, shaker. */
#include "ears.h"
#include "tops.h"
#include "floor.h"
#define N 131072
static float L[N], R[N];
static tops_t t; static tops_set_t ts;
static void one(int note, int vel) { tops_init(&t, RATE); tops_defaults(&ts); tops_on(&t, &ts, note, vel); tops_render(&t, &ts, L, R, N); }
int main(void)
{
    static const struct { int note; const char *name; double quiet_by, lo, hi; } D[] = {
        {42, "closed hat", 0.25, 5000, 14000}, {46, "open hat", 1.2, 5000, 14000}, {39, "clap", 1.0, 700, 5000}, {38, "snare", 0.9, 150, 6000},
        {51, "ride", 2.5, 4000, 14000}, {49, "crash", 2.8, 3000, 14000}, {70, "shaker", 0.4, 4000, 14000}};
    static floor_t f; int i, d; char w[96];
    for (d = 0; d < 7; d++) {
        float pk = 0; int pi = 0; double c;
        one(D[d].note, 110);
        for (i = 0; i < at(0.2); i++) if (fabsf(L[i]) + fabsf(R[i]) > pk) { pk = fabsf(L[i]) + fabsf(R[i]); pi = i; }
        c = centroid(L);
        printf("     (%s: peak %.2f at %.1f ms, centre %.0f Hz, %.1f dB)\n", D[d].name, pk / 2, pi * 1000.0 / RATE, c, rms_db(L, at(0.1)));
        snprintf(w, sizeof w, "the %s sounds at once, under full scale", D[d].name); check(pk / 2 > 0.03f && pk / 2 < 1.0f && rms_db(L, at(0.02)) > rms_db(L + at(0.1), at(0.02)) - 1.0, w);   /* (its first 20 ms are as loud as any later 20: noise has no one peak) */
        snprintf(w, sizeof w, "the %s is silent %.1f s later", D[d].name, D[d].quiet_by); check(rms_db(L + at(D[d].quiet_by), 4096) < -66, w);
        snprintf(w, sizeof w, "the %s's weight is between %.0f and %.0f Hz", D[d].name, D[d].lo, D[d].hi); check(c > D[d].lo && c < D[d].hi, w);
    }
    { static const int cym[4] = {42, 46, 51, 49}; int ok = 1; for (d = 0; d < 4; d++) { double s; one(cym[d], 110); s = peak_share(L, 2000, 16000); if (s > 0.02) ok = 0; printf("     (cymbal %d: its strongest pitch holds %.2f%% of its sound)\n", cym[d], s * 100); }
      check(ok, "no hat, ride or crash rings on one pitch (under 2% of its sound in any one place)"); }
    one(38, 110); check(band_db(L, 120, 400) > band_db(L, 8000, 12000) - 6 && band_db(L, 3000, 9000) > -60, "the snare has a body (120-400 Hz) and a rattle (3-9 kHz)");
    { double a, b; one(38, 127); a = rms_db(L, 4096); b = centroid(L); one(38, 50); printf("     (snare soft against hard: %.1f dB, centre %.0f against %.0f Hz)\n", rms_db(L, 4096) - a, centroid(L), b);
      check(a - rms_db(L, 4096) > 5 && b > centroid(L) * 1.05, "a soft snare is quieter and duller than a hard one"); }
    tops_init(&t, RATE); tops_defaults(&ts); tops_on(&t, &ts, 46, 110); tops_render(&t, &ts, L, R, at(0.1)); tops_on(&t, &ts, 42, 110); tops_render(&t, &ts, L, R, N);
    { double a = rms_db(L + at(0.3), 4096); one(46, 110); check(rms_db(L + at(0.4), 4096) - a > 20, "a closed hat chokes the open one"); }
    { double a; one(46, 110); a = rms_db(L + at(0.25), 4096); tops_init(&t, RATE); tops_defaults(&ts); tops_cc(&ts, 12, 46); tops_cc(&ts, 14, 20); tops_on(&t, &ts, 46, 110); tops_render(&t, &ts, L, R, N);
      check(a - rms_db(L + at(0.25), 4096) > 10, "DECAY (CC 14, after CC 12 picks the drum) shortens it"); }
    tops_init(&t, RATE); tops_defaults(&ts); tops_cc(&ts, 12, 42); tops_cc(&ts, 16, 127); tops_on(&t, &ts, 42, 110); tops_render(&t, &ts, L, R, 8192);
    check(rms_db(R, 4096) - rms_db(L, 4096) > 12, "PAN (CC 16) moves it to the right");
    { int ok = 1, e, n; for (e = 0; e < 2; e++) { tops_init(&t, RATE); tops_defaults(&ts); for (n = 35; n < 82; n++) { tops_cc(&ts, 12, n); tops_cc(&ts, 13, e * 127); tops_cc(&ts, 14, e * 127); tops_cc(&ts, 15, 127); tops_on(&t, &ts, n, 127); }
        tops_render(&t, &ts, L, R, 32768); for (i = 0; i < 32768; i++) if (!isfinite(L[i]) || fabsf(L[i]) > 4.0f) ok = 0; } check(ok, "every drum at once, controls at both ends: finite, bounded"); }
    /* in the engine */
    floor_init(&f, RATE); floor_midi(&f, 0x99, 42, 110); floor_render(&f, L, R, 8192); check(rms_db(L, 4096) > -50, "channel 10, note 42: the hat plays in the engine");
    floor_init(&f, RATE); floor_midi(&f, 0x90, 45, 110); floor_render(&f, L, R, at(0.3)); { double a = rms_db(L + at(0.25), 2048);
      floor_midi(&f, 0x99, 38, 127); floor_midi(&f, 0x99, 39, 127); floor_render(&f, L, R, at(0.2)); printf("     (the bass after a snare and a clap: %.1f dB)\n", band_db(L + at(0.05), 60, 250) - 0);
      floor_init(&f, RATE); floor_midi(&f, 0x90, 45, 110); floor_render(&f, L, R, at(0.3)); floor_render(&f, L, R, at(0.2)); a = band_db(L + at(0.05), 80, 140);
      floor_init(&f, RATE); floor_midi(&f, 0x90, 45, 110); floor_render(&f, L, R, at(0.3)); floor_midi(&f, 0x99, 39, 127); floor_midi(&f, 0x99, 42, 127); floor_render(&f, L, R, at(0.2));
      check(fabs(band_db(L + at(0.05), 80, 140) - a) < 1.0, "a clap or a hat does not pump the bass: only the kick does"); }
    {   /* beside the kick (they were once 18 dB under it and read as weak) */
        static const struct { int note; const char *name; double least; } S[] = {{39, "clap", -7}, {38, "snare", -5}, {46, "open hat", -13}, {42, "closed hat", -15}};
        double kick;
        floor_init(&f, RATE); floor_midi(&f, 0x99, 36, 104); floor_render(&f, L, R, at(0.06)); kick = rms_db(L, at(0.06));
        for (d = 0; d < 4; d++) {
            double v; floor_init(&f, RATE); floor_midi(&f, 0x99, S[d].note, 100); floor_render(&f, L, R, at(0.06)); v = rms_db(L, at(0.06)) - kick;
            printf("     (%s against the kick, their first 60 ms: %.1f dB)\n", S[d].name, v);
            snprintf(w, sizeof w, "the %s is no more than %.0f dB under the kick", S[d].name, -S[d].least); check(v > S[d].least && v < 0, w);
        }
    }
    floor_init(&f, RATE);
    { int bar, q; for (bar = 0; bar < 2; bar++) for (q = 0; q < 16; q++) {       /* two bars of the whole beat with the bass, 138 a minute */
          if (q % 4 == 0) floor_midi(&f, 0x99, 36, 104);
          if (q % 8 == 4) floor_midi(&f, 0x99, 39, 100);
          if (q % 4 == 2) { floor_midi(&f, 0x99, 46, 90); floor_midi(&f, 0x90, 33, 100); }
          if (q % 4 == 3) floor_midi(&f, 0x80, 33, 0);
          if (q % 2 == 1) floor_midi(&f, 0x99, 42, 70);
          floor_render(&f, L, R, at(60.0 / 138 / 4)); }
      printf("     (the whole beat and the bass: the limiter's lowest gain %.2f dB)\n", 20 * log10(floor_limit_min(&f)));
      check(20 * log10(floor_limit_min(&f)) > -1.0, "the whole beat with the bass: the limiter works less than 1 dB"); }
    floor_init(&f, RATE); floor_midi(&f, 0xB9, 11, 0); floor_midi(&f, 0x99, 39, 120); floor_midi(&f, 0x99, 46, 120); floor_render(&f, L, R, at(0.2));
    check(rms_db(L, at(0.2)) < -90, "channel 10's CC 11 is the tops' level: at 0 a clap and a hat are silent");
    floor_midi(&f, 0x99, 36, 120); floor_render(&f, L, R, at(0.2)); check(rms_db(L, at(0.2)) > -30, "and the kick is not touched by it");
    {   /* how long they ring (the clap and the open hat at a little over half their first length: shorter sat better in a mix) */
        static const struct { int note; const char *name; double most; } S[] = {{46, "open hat", 0.217}, {39, "clap", 0.17}};
        for (d = 0; d < 2; d++) { double pk = 0, e, t20 = 0; int i, k;
            floor_init(&f, RATE); floor_midi(&f, 0xB9, 91, 0); floor_midi(&f, 0x99, S[d].note, 100); floor_render(&f, L, R, at(1.0));
            for (i = 0; i + 220 < at(1.0); i += 44) { e = 0; for (k = 0; k < 220; k++) e += L[i + k] * L[i + k]; e = sqrt(e / 220); if (e > pk) pk = e; if (e > pk * 0.1) t20 = i / RATE; }
            printf("     (%s: 20 dB down after %.0f ms)\n", S[d].name, t20 * 1000);
            snprintf(w, sizeof w, "the %s is 20 dB down within %.0f ms", S[d].name, S[d].most * 1000); check(t20 < S[d].most && t20 > 0.08, w); }
    }
    printf(fails ? "tops_test: %d FAILED\n" : "tops_test: all ok\n", fails);
    return fails != 0;
}
