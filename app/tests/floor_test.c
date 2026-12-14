/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Alex Trzyna */
/* FLOOR's DSP on this computer: the kick, the bass, and the two together under the pump. */
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "kick.h"
#include "bass.h"
#include "floor.h"
#define RATE 44117.6f
#define N 65536
static float A[N], B[N], L[N], R[N];
static int fails;
static void check(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); fails += !ok; }
static double rms_db(const float *x, int n) { double e = 0; int i; for (i = 0; i < n; i++) e += (double)x[i] * x[i]; return 10 * log10(e / n + 1e-20); }
static double pitch_hz(const float *x, int n)    /* from rising zero crossings, the ends interpolated */
{
    int i, c = 0; double first = 0, last = 0;
    for (i = 1; i < n; i++) if (x[i - 1] < 0 && x[i] >= 0) { double t = i - 1 + (0 - x[i - 1]) / (x[i] - x[i - 1]); if (!c) first = t; last = t; c++; }
    return c > 1 ? (c - 1) * RATE / (last - first) : 0;
}
static double low_db(const float *x, int n)      /* the level under about 150 Hz (two one-pole low-passes) */
{
    double a = 0, b = 0, e = 0, k = 1 - exp(-2 * M_PI * 150 / RATE); int i;
    for (i = 0; i < n; i++) { a += k * (x[i] - a); b += k * (a - b); e += b * b; }
    return 10 * log10(e / n + 1e-20);
}
static double cents(double f, double want) { return 1200 * log2(f / want); }
static int at(double s) { return (int)(s * RATE); }
static void bass_render1(bass_t *b, const bass_set_t *s, float *out, uint32_t n)   /* the sine and the rest, summed */
{
    static float sub[N]; uint32_t i;
    bass_render(b, s, sub, out, n); for (i = 0; i < n; i++) out[i] += sub[i];
}

static int fk_n;
static int fk_take(void (*fn)(uint32_t), uint32_t a) { fk_n++; fn(a); return 1; }
static int fk_refuse(void (*fn)(uint32_t), uint32_t a) { (void)fn; (void)a; fk_n++; return 0; }
static int fk_lose(void (*fn)(uint32_t), uint32_t a) { (void)fn; (void)a; fk_n++; return 1; }
static int jn_ok(void) { return 0; }
static int jn_lost(void) { return -1; }
int main(void)
{
    kick_t k; kick_set_t ks; bass_t b; bass_set_t bs; static floor_t f; int i;
    double hz, d;
    /* ---- the kick */
    kick_init(&k, RATE); kick_defaults(&ks);
    kick_trig(&k, 1.0f); kick_render(&k, &ks, A, N);
    { float pk = 0; int pi = 0; for (i = 0; i < N; i++) if (fabsf(A[i]) > pk) { pk = fabsf(A[i]); pi = i; }
      printf("     (kick: peak %.2f at %.1f ms)\n", pk, pi * 1000.0 / RATE);
      check(pk > 0.5f && pk <= 1.0f && pi < at(0.012), "the kick peaks in its first 12 ms, between half and full scale"); }
    hz = pitch_hz(A + at(0.10), at(0.12)); printf("     (its tail: %.1f Hz)\n", hz);
    check(fabs(cents(hz, 55.0)) < 20, "its tail sits on the note it is tuned to (A1 by default)");
    check(pitch_hz(A, at(0.012)) > 3 * 55.0, "it starts more than three times higher: the punch");
    check(rms_db(A + at(0.9), 4096) < -70, "0.9 s later it is silent");
    { double m = 0; for (i = 0; i < at(0.5); i++) m += A[i]; check(fabs(m / at(0.5)) < 0.002, "it carries no DC"); }
    kick_init(&k, RATE); kick_trig(&k, 0.5f); kick_render(&k, &ks, B, 8192);
    d = rms_db(A, 8192) - rms_db(B, 8192); check(d > 4 && d < 9, "half the velocity: about 6 dB less");
    kick_init(&k, RATE); ks.tune = 38; kick_trig(&k, 1.0f); kick_render(&k, &ks, B, N);
    check(fabs(cents(pitch_hz(B + at(0.10), at(0.12)), 73.42)) < 20, "TUNE moves the tail (D2)");
    kick_defaults(&ks); kick_init(&k, RATE); kick_trig(&k, 1.0f); kick_render(&k, &ks, B, at(0.11)); kick_trig(&k, 1.0f); kick_render(&k, &ks, B + at(0.11), 4096);
    { float st = 0; for (i = at(0.11) - 8; i < at(0.11) + 64; i++) if (fabsf(B[i] - B[i - 1]) > st) st = fabsf(B[i] - B[i - 1]); printf("     (struck again mid-tail: the largest step %.3f)\n", st);
      check(st < 0.25f, "struck again while it rings: no click"); }
    kick_init(&k, RATE); ks.tail = 0.1f; kick_trig(&k, 1.0f); kick_render(&k, &ks, B, N); d = rms_db(B + at(0.25), 2048);
    ks.tail = 0.9f; kick_init(&k, RATE); kick_trig(&k, 1.0f); kick_render(&k, &ks, B, N);
    check(rms_db(B + at(0.25), 2048) - d > 20, "TAIL makes it longer");
    { int ok = 1; kick_set_t e; for (i = 0; i < 2; i++) { int j; e.tune = i ? 60 : 12; e.punch = e.click = e.drive = e.tail = e.level = (float)i; kick_init(&k, RATE); kick_trig(&k, 1.0f); kick_render(&k, &e, B, 16384);
        for (j = 0; j < 16384; j++) if (!isfinite(B[j]) || fabsf(B[j]) > 1.5f) ok = 0; } check(ok, "every control at both ends: finite, bounded"); }
    /* ---- the bass */
    bass_init(&b, RATE); bass_defaults(&bs);
    bass_on(&b, 45, 100); bass_render1(&b, &bs, A, 16384); bass_off(&b, 45); bass_render1(&b, &bs, A + 16384, N - 16384);
    { double a2 = 0, c2 = 0, kf = 1 - exp(-2 * M_PI * 160 / RATE); static float lp[N]; for (i = 0; i < 16384; i++) { a2 += kf * (A[i] - a2); c2 += kf * (a2 - c2); lp[i] = (float)c2; }
      hz = pitch_hz(lp + 4096, 8192); printf("     (bass A2: %.2f Hz, level %.1f dB)\n", hz, rms_db(A, 16384));
      check(fabs(cents(hz, 110.0)) < 5, "the bass plays the note"); }
    check(rms_db(A + at(1.2), 4096) < -70, "after the key is up it falls silent");
    bass_init(&b, RATE); bass_on(&b, 45, 100); bass_render(&b, &bs, B, A, 16384);   /* (the filtered part alone: the sine under it never changes) */
    { double e0 = 0, e1 = 0; for (i = 1; i < 2048; i++) e0 += (A[i] - A[i - 1]) * (A[i] - A[i - 1]); for (i = 12001; i < 14048; i++) e1 += (A[i] - A[i - 1]) * (A[i] - A[i - 1]);
      printf("     (the bass's top: %.1f dB more at the start)\n", 10 * log10(e0 / e1));
      check(10 * log10(e0 / e1) > 6, "it is brighter as it starts than a quarter second in: the filter's envelope"); }
    bass_init(&b, RATE); bass_on(&b, 45, 100); bass_render1(&b, &bs, A, 3000); bass_off(&b, 45); bass_render1(&b, &bs, A + 3000, 9000); bass_on(&b, 45, 100); bass_render1(&b, &bs, B, 512);
    bass_init(&b, RATE); bass_on(&b, 45, 100); bass_render1(&b, &bs, A, 512);
    { double e = 0, s = 0; for (i = 32; i < 512; i++) { e += (A[i] - B[i]) * (A[i] - B[i]); s += A[i] * A[i]; } printf("     (the same note again against the first: %.1f dB apart)\n", 10 * log10(e / s + 1e-20));
      check(10 * log10(e / s + 1e-20) < -20, "the same note struck again starts the same way: the wave restarts"); }
    bass_init(&b, RATE); bs.glide = 0.5f; bass_on(&b, 45, 100); bass_render1(&b, &bs, A, 8192); bass_on(&b, 57, 100); bass_render1(&b, &bs, A, 512);
    check(bass_hz(&b) > 112 && bass_hz(&b) < 215, "a second key while the first is held: it glides there");
    bass_off(&b, 57); bass_render1(&b, &bs, A, 64); check(bass_note(&b) == 45, "the newer key let go: back to the one still held");
    bass_off(&b, 45); bass_render1(&b, &bs, A, 64); check(bass_note(&b) == -1, "both up: nothing held");
    { int ok = 1, e; for (e = 0; e < 2; e++) { int j; bs.cutoff = bs.reso = bs.env = bs.decay = bs.drive = bs.sub = bs.mix = bs.glide = bs.level = bs.release = (float)e; bass_init(&b, RATE); bass_on(&b, e ? 96 : 12, 127); bass_render1(&b, &bs, B, 16384);
        for (j = 0; j < 16384; j++) if (!isfinite(B[j]) || fabsf(B[j]) > 2.5f) ok = 0; } check(ok, "every control at both ends: finite, bounded"); }
    /* ---- together */
    floor_init(&f, RATE);
    floor_midi(&f, 0x99, 36, 110); floor_render(&f, A, R, at(0.5));            /* the kick alone */
    { double kick_low = low_db(A, at(0.15)), worst = 0; int n, quiet = 1;
      for (n = 33; n <= 44; n++) {
          floor_init(&f, RATE); floor_midi(&f, 0x99, 36, 110); floor_midi(&f, 0x90, n, 110); floor_render(&f, L, R, at(0.5));
          d = low_db(L, at(0.15)) - kick_low; if (fabs(d) > fabs(worst)) worst = d;
          { double early = rms_db(L, at(0.03)), kearly = rms_db(A, at(0.03)); if (fabs(early - kearly) > 1.0) quiet = 0; }
      }
      printf("     (kick with a bass note on it, twelve notes: its low end changes by at most %.2f dB)\n", worst);
      check(fabs(worst) < 1.5, "a bass note on the kick, any of twelve: the kick's low end is as it is alone");
      check(quiet, "and the kick's first 30 ms are untouched"); }
    floor_init(&f, RATE); floor_midi(&f, 0x90, 45, 110); floor_render(&f, B, R, at(0.5));   /* the bass alone, no kick */
    floor_init(&f, RATE); floor_midi(&f, 0x99, 36, 110); floor_midi(&f, 0x90, 45, 110); floor_render(&f, L, R, at(0.5));
    for (i = 0; i < at(0.5); i++) L[i] -= A[i];                                /* what the bass adds */
    d = rms_db(B + at(0.005), at(0.03)) - rms_db(L + at(0.005), at(0.03)); printf("     (the bass under the kick: %.1f dB down at first, %.1f dB by 0.4 s)\n", d, rms_db(B + at(0.4), at(0.05)) - rms_db(L + at(0.4), at(0.05)));
    check(d > 12, "the bass is at least 12 dB down while the kick hits");
    check(fabs(rms_db(B + at(0.4), at(0.05)) - rms_db(L + at(0.4), at(0.05))) < 1.0, "and back within 1 dB by 0.4 s");
    floor_init(&f, RATE); floor_midi(&f, 0xB0, 85, 0); floor_midi(&f, 0xB9, 7, 0); floor_midi(&f, 0x99, 36, 110); floor_midi(&f, 0x90, 45, 110); floor_render(&f, L, R, at(0.1));   /* (the kick turned down: only its pump would show) */
    check(fabs(rms_db(B + at(0.005), at(0.03)) - rms_db(L + at(0.005), at(0.03))) < 1.0, "pump depth 0 (CC 85 on the bass's channel): no ducking");
    floor_init(&f, RATE);
    { float pk = 0; int bar, s; for (bar = 0; bar < 2; bar++) for (s = 0; s < 16; s++) {      /* a bar of four kicks and an off-beat bass, 138 a minute */
          if (s % 4 == 0) floor_midi(&f, 0x99, 36, 110);
          if (s % 4 == 2) floor_midi(&f, 0x90, 33, 105);
          if (s % 4 == 3) floor_midi(&f, 0x80, 33, 0);
          floor_render(&f, L, R, at(60.0 / 138 / 4)); for (i = 0; i < at(60.0 / 138 / 4); i++) { if (fabsf(L[i]) > pk) pk = fabsf(L[i]); if (L[i] != R[i]) pk = 9; } }
      printf("     (two bars of kick and off-beat bass: peak %.2f, the limiter's lowest gain %.2f dB)\n", pk, 20 * log10(floor_limit_min(&f)));
      check(pk < 0.98f, "kick and bass together stay under full scale, the same in both speakers");
      check(20 * log10(floor_limit_min(&f)) > -1.0, "and the limiter works less than 1 dB"); }
    floor_init(&f, RATE); floor_midi(&f, 0x99, 36, 110); floor_midi(&f, 0x90, 45, 110); floor_midi(&f, 0xB0, 123, 0); floor_midi(&f, 0xB9, 123, 0); floor_render(&f, L, R, N);
    check(rms_db(L + at(1.0), 4096) < -70, "all notes off: silence");
    {   /* the square must add to the low end, not cancel it (with SQUARE MIX up the bass once lost 8 dB and its weight) */
        static floor_t g; static float gl[20000], gr[20000]; double e0 = 0, e1 = 0; int i2;
        floor_init(&g, RATE); floor_midi(&g, 0x90, 33, 100); floor_render(&g, gl, gr, 20000); for (i2 = 4000; i2 < 20000; i2++) e0 += gl[i2] * gl[i2];
        floor_init(&g, RATE); floor_midi(&g, 0xB0, 26, 76); floor_midi(&g, 0x90, 33, 100); floor_render(&g, gl, gr, 20000); for (i2 = 4000; i2 < 20000; i2++) e1 += gl[i2] * gl[i2];
        printf("     (the bass with the square mixed in, against the saw alone: %.1f dB)\n", 10 * log10(e1 / e0));
        check(10 * log10(e1 / e0) > -2.0, "mixing in the square keeps the bass's level (within 2 dB)");
    }
    {   /* what the screen shows: each part's level (kick, bass, tops, pad, pluck, lift), 0..1, and the kick's age */
        static floor_t g; static float gl[8192], gr[8192]; int pt, o, ok = 1; char w[120];
        static const struct { int st, note, part; } M[6] = {{0x99, 36, 0}, {0x90, 33, 1}, {0x99, 46, 2}, {0x91, 57, 3}, {0x92, 69, 4}, {0x93, 65, 5}};
        floor_init(&g, RATE); floor_render(&g, gl, gr, 512); for (o = 0; o < 6; o++) if (floor_meter(&g, o) != 0.0f) ok = 0;
        check(ok, "nothing playing: every part's meter is 0");
        for (pt = 0; pt < 6; pt++) {
            floor_init(&g, RATE); floor_midi(&g, 0xB0 | (M[pt].st & 15), 91, 0); floor_midi(&g, M[pt].st, M[pt].note, 120); floor_render(&g, gl, gr, pt == 3 ? 8192 : 2048);
            ok = floor_meter(&g, M[pt].part) > 0.25f; for (o = 0; o < 6; o++) if (o != M[pt].part && floor_meter(&g, o) > 0.02f) ok = 0;
            snprintf(w, sizeof w, "part %d alone lights its own meter and no other (%.2f)", pt, floor_meter(&g, M[pt].part)); check(ok, w);
        }
        floor_init(&g, RATE); check(floor_kick_age(&g) > 5.0f, "no kick yet: its age is long");
        floor_midi(&g, 0x99, 36, 120); floor_render(&g, gl, gr, 4412); check(fabs(floor_kick_age(&g) - 0.1) < 0.005, "0.1 s after a kick its age is 0.1 s");
        floor_render(&g, gl, gr, 8192); floor_render(&g, gl, gr, 8192); floor_render(&g, gl, gr, 8192); floor_render(&g, gl, gr, 8192); check(floor_meter(&g, 0) < 0.02f, "a meter falls back when its part is quiet");
    }
    printf(fails ? "floor_test: %d FAILED\n" : "floor_test: all ok\n", fails);
        {   /* two cores: the same samples whether the side is handed over, refused, or dropped after being taken */
        static floor_t a, b; static float al[64], ar[64], bl[64], br[64]; int k, mode, same = 1, calls;
        for (mode = 0; mode < 3; mode++) {
            floor_init(&a, 44117.6f); floor_init(&b, 44117.6f);
            b.fork = mode == 0 ? fk_take : mode == 1 ? fk_refuse : fk_lose; b.join = mode == 2 ? jn_lost : jn_ok; fk_n = 0;
            for (k = 0; k < 600; k++) {
                if (k % 80 == 0) { int j; for (j = 0; j < 2; j++) { floor_t *f = j ? &b : &a;
                    floor_midi(f, 0x99, 36, 110); floor_midi(f, 0x90, 33, 100); floor_midi(f, 0x91, 57, 90); floor_midi(f, 0x92, 69, 100); floor_midi(f, 0x93, 60, 100); } }
                floor_render(&a, al, ar, 64); floor_render(&b, bl, br, 64);
                if (memcmp(al, bl, sizeof al) || memcmp(ar, br, sizeof ar)) same = 0;
            }
            calls = fk_n;
            check(same && calls == 600, mode == 0 ? "the side handed to another core: the same sound" : mode == 1 ? "the other core refusing: the same sound" : "the other core dropping the job: the same sound");
        }
    }
    {   /* every control reads back what it was set to (the panel's knobs and the saved kit rely on it) */
        static floor_t g; uint32_t ch, cc; int bad = 0, n = 0, v;
        static const int V[3] = {30, 44, 101};
        floor_init(&g, 44117.6f);
        for (ch = 0; ch < 16; ch++) for (cc = 0; cc < 120; cc++) {
            if (floor_get(&g, ch, cc) < 0) continue;
            n++;
            for (v = 0; v < 3; v++) {
                int want = V[v];
                if (ch == 9 && cc == 90) want = 1 + v * 3;
                if (ch == 9 && cc == 20 && want > 48) want = 48;   /* (the kick's tune: 24..48) */
                floor_midi(&g, 0xB0u | ch, cc, (uint32_t)want);
                if (floor_get(&g, ch, cc) != want) { bad++; printf("     ch %u cc %u: set %d, read %d\n", (unsigned)ch, (unsigned)cc, want, floor_get(&g, ch, cc)); }
            }
        }
        check(bad == 0 && n >= 55, "every control reads back the value it was given");
        check(floor_get(&g, 9, 3) == -1 && floor_get(&g, 5, 7) == -1, "and one that does not exist says so");
    }
    return fails != 0;
}
