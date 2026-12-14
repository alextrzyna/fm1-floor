/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Alex Trzyna */
/* FLOOR's pad and pluck (one six-note engine, two settings), the reverb and delay sends, and the low end kept in the middle. */
#include "ears.h"
#include "poly.h"
#include "floor.h"
#define N 262144
static float L[N], R[N], A[N];
static poly_t p; static poly_set_t ps;
static double corr(const float *a, const float *b, int n) { double c = 0, x = 0, y = 0; int i; for (i = 0; i < n; i++) { c += a[i] * b[i]; x += a[i] * a[i]; y += b[i] * b[i]; } return c / sqrt(x * y + 1e-30); }
static double lowpitch(const float *x, int n)        /* the shortest lag (110 to 440 Hz) at which the wave repeats */
{ double best = -1, c[404]; int k, i, at0 = 0; if (n > 16384) n = 16384;
  for (k = 98; k < 404; k++) { double a = 0, e1 = 0, e2 = 0; for (i = 0; i + k < n; i++) { a += x[i] * x[i + k]; e1 += x[i] * x[i]; e2 += x[i + k] * x[i + k]; } c[k] = a / sqrt(e1 * e2 + 1e-30); if (c[k] > best) best = c[k]; }
  for (k = 100; k < 402; k++) if (c[k] > 0.95 * best && c[k] >= c[k - 1] && c[k] >= c[k + 1]) { at0 = k; break; }
  if (!at0) return 0;
  { double d = c[at0 - 1] - 2 * c[at0] + c[at0 + 1], o = d != 0 ? 0.5 * (c[at0 - 1] - c[at0 + 1]) / d : 0; return RATE / (at0 + o); } }
int main(void)
{
    static floor_t f; int i; double a, b;
    /* ---- the pad */
    poly_init(&p, RATE); poly_pad(&ps); ps.detune = 0.0f;
    poly_on(&p, 57, 100); poly_render(&p, &ps, L, R, at(2.0)); for (i = 0; i < at(1.0); i++) A[i] = L[at(0.8) + i] + R[at(0.8) + i];
    a = lowpitch(A, at(1.0)); poly_init(&p, RATE); poly_pad(&ps);
    poly_on(&p, 57, 100); poly_render(&p, &ps, L, R, at(2.0)); poly_off(&p, 57); poly_render(&p, &ps, L + at(2.0), R + at(2.0), at(3.5));
    printf("     (pad A3, its saws together: %.2f Hz; %.1f dB at 20 ms, %.1f dB at 1 s)\n", a, rms_db(L + at(0.01), 1024), rms_db(L + at(1.0), 4096));
    check(fabs(1200 * log2(a / 220.0)) < 5, "the pad plays the note");
    check(rms_db(L + at(1.0), 4096) - rms_db(L + at(0.01), 1024) > 10, "it swells in: 10 dB quieter in its first 30 ms than a second on");
    check(corr(L + at(1.0), R + at(1.0), 16384) < 0.9, "it is wide: the two speakers differ");
    { double m = 0, s = 0; for (i = at(1.0); i < at(1.5); i++) { m += (L[i] + R[i]) * (L[i] + R[i]); s += (L[i] - R[i]) * (L[i] - R[i]); } check(m > s, "and survives being summed to one speaker (more in the middle than at the sides)"); }
    check(rms_db(L + at(5.2), 4096) < -70, "3 s after the key is up it is silent");
    a = rms_db(L + at(1.0), 8192);
    poly_init(&p, RATE); for (i = 0; i < 6; i++) poly_on(&p, 45 + 5 * i, 100); poly_render(&p, &ps, L, R, at(1.5)); b = rms_db(L + at(1.0), 8192);
    printf("     (six notes against one: %.1f dB; voices sounding %d)\n", b - a, poly_count(&p));
    check(b - a > 4 && poly_count(&p) == 6, "six notes sound together");
    poly_on(&p, 90, 100); poly_render(&p, &ps, L, R, 4096); check(poly_count(&p) == 6 && poly_has(&p, 90) && !poly_has(&p, 45), "a seventh takes the oldest one's place");
    /* ---- the pluck */
    poly_init(&p, RATE); poly_pluck(&ps); poly_on(&p, 69, 110); poly_render(&p, &ps, L, R, at(1.5));
    { float pk = 0; int pi = 0; for (i = 0; i < at(0.3); i++) if (fabsf(L[i]) > pk) { pk = fabsf(L[i]); pi = i; }
      printf("     (pluck: peak %.2f at %.1f ms; %.1f dB at 0.6 s against its first 50 ms; centre %.0f Hz then %.0f Hz)\n", pk, pi * 1000.0 / RATE, rms_db(L + at(0.6), 2048) - rms_db(L, at(0.05)), centroid(L), centroid(L + at(0.25)));
      check(pi < at(0.02) && pk > 0.08f && pk < 0.9f, "the pluck speaks within 20 ms"); }
    check(rms_db(L, at(0.05)) - rms_db(L + at(0.6), 2048) > 15, "held, it has died away by 0.6 s (15 dB): a pluck, not an organ");
    check(centroid(L) > 1.4 * centroid(L + at(0.25)), "it is brightest as it starts");
    { int ok = 1, e, k; for (e = 0; e < 2; e++) { float *v = (float *)&ps; poly_pluck(&ps); for (k = 0; k < 12; k++) v[k] = (float)e; poly_init(&p, RATE); for (k = 0; k < 9; k++) poly_on(&p, e ? 100 + k : 12 + k, 127);
        poly_render(&p, &ps, L, R, 32768); for (i = 0; i < 32768; i++) if (!isfinite(L[i]) || fabsf(L[i]) > 6.0f) ok = 0; } check(ok, "every control at both ends, nine keys: finite, bounded"); }
    /* ---- in the engine */
    floor_init(&f, RATE); floor_midi(&f, 0x91, 57, 100); floor_render(&f, L, R, at(1.0)); check(rms_db(L + at(0.8), 4096) > -50, "channel 2: the pad");
    a = rms_db(L + at(0.9), 2048); floor_midi(&f, 0xB9, 7, 0); floor_midi(&f, 0x99, 36, 127); floor_render(&f, L, R, at(0.05)); printf("     (the pad as a kick hits: %.1f dB)\n", rms_db(L + at(0.02), 1024) - a);
    check(a - rms_db(L + at(0.02), 1024) > 6, "the kick pumps the pad (more than 6 dB)");
    floor_init(&f, RATE); floor_midi(&f, 0x92, 69, 110); floor_render(&f, L, R, at(0.5)); check(rms_db(L, 4096) > -50, "channel 3: the pluck");
    /* the sends */
    floor_init(&f, RATE); floor_midi(&f, 0xB9, 91, 0); floor_midi(&f, 0x99, 39, 120); floor_render(&f, L, R, at(3.0)); a = rms_db(L + at(0.6), 8192);
    floor_init(&f, RATE); floor_midi(&f, 0xB9, 91, 90); floor_midi(&f, 0x99, 39, 120); floor_render(&f, L, R, N); b = rms_db(L + at(0.6), 8192);
    printf("     (a clap, 0.6 s on: dry %.1f dB, with the reverb %.1f dB; %.1f dB at 5.5 s)\n", a, b, rms_db(L + at(5.5), 8192));
    check(b - a > 15 && b > -62 && rms_db(L + at(5.5), 8192) < -75, "the reverb send (CC 91) gives a clap a tail that ends");
    check(corr(L + at(0.5), R + at(0.5), 16384) < 0.6, "the reverb is wide");
    floor_init(&f, RATE); floor_midi(&f, 0xB2, 94, 100); floor_midi(&f, 0xB2, 91, 0); floor_midi(&f, 0xB2, 72, 0); floor_midi(&f, 0x92, 81, 120); floor_render(&f, L, R, 2048); floor_midi(&f, 0x82, 81, 0); floor_render(&f, L + 2048, R + 2048, at(1.0));
    { const int e = at(0.75 * 60.0 / 138); float pk = 0; int pi = 0; for (i = at(0.2); i < at(0.6); i++) if (fabsf(L[i]) + fabsf(R[i]) > pk) { pk = fabsf(L[i]) + fabsf(R[i]); pi = i; }
      printf("     (a short pluck's echo: loudest at %.0f ms; three sixteenths at 138 are %.0f ms)\n", pi * 1000.0 / RATE, e * 1000.0 / RATE);
      check(pi > e - at(0.004) && pi < e + at(0.03), "the delay send (CC 94) answers three sixteenths later, by the tempo"); }
    /* the low end in the middle */
    floor_init(&f, RATE); floor_midi(&f, 0xB1, 27, 127); floor_midi(&f, 0x91, 33, 110); floor_midi(&f, 0x91, 40, 110); floor_render(&f, L, R, at(2.0));
    { static float ll[32768], lr[32768], hl[32768], hr[32768]; double x = 0, y = 0, u = 0, v = 0, k = 1 - exp(-2 * M_PI * 70 / RATE);
      for (i = 0; i < 32768; i++) { x += k * (L[at(1.0) + i] - x); u += k * (x - u); y += k * (R[at(1.0) + i] - y); v += k * (y - v); ll[i] = (float)u; lr[i] = (float)v; hl[i] = L[at(1.0) + i] - (float)x; hr[i] = R[at(1.0) + i] - (float)y; }
      printf("     (a wide low pad: under 70 Hz the speakers agree %.3f; above, %.3f)\n", corr(ll, lr, 32768), corr(hl, hr, 32768));
      check(corr(ll, lr, 32768) > 0.97 && corr(hl, hr, 32768) < 0.9, "the lows are in the middle; the rest stays wide"); }
    floor_init(&f, RATE);
    { int bar, q; float pk = 0; for (bar = 0; bar < 4; bar++) for (q = 0; q < 16; q++) {       /* everything at once, four bars */
          if (q == 0) { int n; for (n = 0; n < 4; n++) floor_midi(&f, 0x91, 57 + 4 * n - (n == 3), 90); if (bar == 0) { floor_midi(&f, 0x93, 65, 110); floor_midi(&f, 0x99, 49, 100); } }
          if (q % 4 == 0) floor_midi(&f, 0x99, 36, 108);
          if (q % 8 == 4) floor_midi(&f, 0x99, 39, 100);
          if (q % 4 == 2) { floor_midi(&f, 0x99, 46, 90); floor_midi(&f, 0x90, 33, 100); }
          if (q % 4 == 3) floor_midi(&f, 0x80, 33, 0);
          if (q % 2 == 0) { floor_midi(&f, 0x92, 69 + (q * 5) % 12, 100); }
          floor_render(&f, L, R, at(60.0 / 138 / 4)); for (i = 0; i < at(60.0 / 138 / 4); i++) if (fabsf(L[i]) > pk) pk = fabsf(L[i]); }
      printf("     (every part for four bars: peak %.2f, the limiter's lowest gain %.2f dB)\n", pk, 20 * log10(floor_limit_min(&f)));
      check(pk <= 0.95f && 20 * log10(floor_limit_min(&f)) > -2.0, "every part at once: under full scale, the limiter working less than 2 dB"); }
    printf(fails ? "poly_test: %d FAILED\n" : "poly_test: all ok\n", fails);
    return fails != 0;
}
