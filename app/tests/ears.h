/* SPDX-License-Identifier: MPL-2.0 */
/* The tests' ears: a spectrum of 8192 frames, its centre of weight, a band's level, how much of a band one bin holds. */
#pragma once
#include <math.h>
#include <stdio.h>
#define RATE 44117.6f
#define EN 8192
static int fails;
static void check(int ok, const char *what) { printf("%s %s\n", ok ? "ok  " : "FAIL", what); fails += !ok; }
static double e_mag[EN / 2];
static void spectrum(const float *x)             /* the first EN frames of x, windowed */
{
    static double re[EN], im[EN]; int i, j, k, len;
    for (i = 0; i < EN; i++) { re[i] = x[i] * (0.5 - 0.5 * cos(2 * M_PI * i / EN)); im[i] = 0; }
    for (i = 1, j = 0; i < EN; i++) { int bit = EN >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit;
        if (i < j) { double t = re[i]; re[i] = re[j]; re[j] = t; } }
    for (len = 2; len <= EN; len <<= 1) { double ang = -2 * M_PI / len, wr = cos(ang), wi = sin(ang);
        for (i = 0; i < EN; i += len) { double cr = 1, ci = 0; for (k = 0; k < len / 2; k++) {
            double ur = re[i + k], ui = im[i + k], vr = re[i + k + len / 2] * cr - im[i + k + len / 2] * ci, vi = re[i + k + len / 2] * ci + im[i + k + len / 2] * cr, t;
            re[i + k] = ur + vr; im[i + k] = ui + vi; re[i + k + len / 2] = ur - vr; im[i + k + len / 2] = ui - vi; t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t; } } }
    for (i = 0; i < EN / 2; i++) e_mag[i] = re[i] * re[i] + im[i] * im[i];
}
static int e_bin(double hz) { int b = (int)(hz * EN / RATE); return b < 1 ? 1 : b > EN / 2 - 1 ? EN / 2 - 1 : b; }
static double centroid(const float *x) { double a = 0, b = 0; int i; spectrum(x); for (i = 1; i < EN / 2; i++) { a += e_mag[i] * i; b += e_mag[i]; } return b > 0 ? a / b * RATE / EN : 0; }
static double band_db(const float *x, double f0, double f1) { double e = 0; int i; spectrum(x); for (i = e_bin(f0); i <= e_bin(f1); i++) e += e_mag[i]; return 10 * log10(e / ((double)EN * EN) + 1e-20); }
static double peak_share(const float *x, double f0, double f1)   /* of a band's energy, the part in its strongest three bins */
{ double e = 0, m = 0; int i; spectrum(x); for (i = e_bin(f0); i <= e_bin(f1); i++) { double t = e_mag[i - 1] + e_mag[i] + e_mag[i + 1]; e += e_mag[i]; if (t > m) m = t; } return e > 0 ? m / e : 0; }
static double rms_db(const float *x, int n) { double e = 0; int i; for (i = 0; i < n; i++) e += (double)x[i] * x[i]; return 10 * log10(e / n + 1e-20); }
static int at(double s) { return (int)(s * RATE); }
