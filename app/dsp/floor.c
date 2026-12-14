/* SPDX-License-Identifier: MPL-2.0 */
#include "floor.h"
#include "fastmath.h"

void floor_init(floor_t *f, float rate)
{
    f->rate = rate; f->fork = 0; f->join = 0;
    kick_init(&f->kick, rate); kick_defaults(&f->ks);
    bass_init(&f->bass, rate); bass_defaults(&f->bs);
    f->pump_t = 10.0f; f->pump_v = 0.0f; f->pump_time = 0.4f; f->bass_pump = 0.92f; f->bass_g = 1.0f;
    tops_init(&f->tops, rate); tops_defaults(&f->ts);
    lift_init(&f->lift, rate); lift_defaults(&f->ls);
    poly_init(&f->pad, rate); poly_pad(&f->pads); poly_init(&f->pluck, rate); poly_pluck(&f->plucks);
    f->pad_pump = 0.72f; f->pluck_pump = 0.25f; f->pad_g = f->pluck_g = 1.0f; f->side1 = f->side2 = 0.0f;
    { static const float RV[6] = {0.0f, 0.0f, 0.16f, 0.3f, 0.35f, 0.22f}, DL[6] = {0.0f, 0.0f, 0.0f, 0.12f, 0.0f, 0.32f}; int i; for (i = 0; i < 6; i++) { f->rev[i] = RV[i]; f->del[i] = DL[i]; } }
    fx_init(&f->fx, rate);
    f->tops_level = 1.0f;
    { int i; for (i = 0; i < 6; i++) f->meter[i] = 0.0f; }
    f->bpm = 138.0f; f->lift_pump = 0.45f; f->lift_g = 1.0f;
    f->lim = f->lim_min = 1.0f;
}
float floor_meter(const floor_t *f, int part) { return part >= 0 && part < 6 ? f->meter[part] : 0.0f; }
float floor_kick_age(const floor_t *f) { return f->pump_t; }
void floor_tempo(floor_t *f, float bpm) { if (bpm >= 30.0f && bpm <= 300.0f) f->bpm = bpm; }
float floor_limit_min(const floor_t *f) { return f->lim_min; }

void floor_midi(floor_t *f, uint32_t st, uint32_t d1, uint32_t d2)
{
    const uint32_t ch = st & 15u, kind = st & 0xF0u;
    const float v = (float)d2 * (1.0f / 127.0f);
    if (kind == 0x90u && d2) {
        if (ch == 9u) {
            if (d1 == 36u || d1 == 35u) {
                float vel = v * (d1 == 35u ? 0.6f : 1.0f);
                kick_trig(&f->kick, vel); f->pump_t = 0.0f; f->pump_v = vel > 0.87f ? 1.0f : vel * (1.0f / 0.87f);
            } else tops_on(&f->tops, &f->ts, (int)d1, (int)d2);
        } else if (ch == 0u) bass_on(&f->bass, (int)d1, (int)d2);
        else if (ch == 3u) lift_on(&f->lift, (int)d1, (int)d2);
        else if (ch == 1u) poly_on(&f->pad, (int)d1, (int)d2);
        else if (ch == 2u) poly_on(&f->pluck, (int)d1, (int)d2);
    } else if (kind == 0x80u || kind == 0x90u) {
        if (ch == 0u) bass_off(&f->bass, (int)d1);
        else if (ch == 3u) lift_off(&f->lift, (int)d1);
        else if (ch == 1u) poly_off(&f->pad, (int)d1);
        else if (ch == 2u) poly_off(&f->pluck, (int)d1);
    } else if (kind == 0xB0u) {
        if (d1 == 120u || d1 == 123u) { if (ch == 0u) bass_all_off(&f->bass); else if (ch == 3u) lift_all_off(&f->lift); else if (ch == 1u) poly_all_off(&f->pad); else if (ch == 2u) poly_all_off(&f->pluck); return; }
        if (d1 == 91u || d1 == 94u) {            /* the sends, a part a channel */
            static const int8_t PART[16] = {1, 4, 5, 3, -1, -1, -1, -1, -1, 2, -1, -1, -1, -1, -1, -1};
            if (PART[ch] >= 0) (d1 == 91u ? f->rev : f->del)[PART[ch]] = v;
            return;
        }
        if (ch == 9u) switch (d1) {
            case 20: f->ks.tune = (float)(d2 < 24u ? 24u : d2 > 48u ? 48u : d2); break;
            case 21: f->ks.punch = v; break;
            case 22: f->ks.click = v; break;
            case 23: f->ks.drive = v; break;
            case 24: f->ks.tail = v; break;
            case 7: f->ks.level = v; break;
            case 11: f->tops_level = v * 1.25f; break;
            case 86: f->pump_time = v; break;
            case 87: f->bpm = 60.0f + (float)d2; break;
            case 88: f->fx.size = v; break;
            case 89: f->fx.feedback = v; break;
            case 90: f->fx.div = (int)(d2 < 1u ? 1u : d2 > 8u ? 8u : d2); break;
            default: tops_cc(&f->ts, (int)d1, (int)d2); break;
        } else if (ch == 0u) switch (d1) {
            case 74: f->bs.cutoff = v; break;
            case 71: f->bs.reso = v; break;
            case 24: f->bs.env = v; break;
            case 75: f->bs.decay = v; break;
            case 23: f->bs.drive = v; break;
            case 25: f->bs.sub = v; break;
            case 26: f->bs.mix = v; break;
            case 5: f->bs.glide = v; break;
            case 7: f->bs.level = v; break;
            case 72: f->bs.release = v; break;
            case 85: f->bass_pump = v; break;
            default: break;
        } else if (ch == 1u || ch == 2u) {
            poly_set_t *p = ch == 1u ? &f->pads : &f->plucks;
            switch (d1) {
            case 73: p->attack = v; break; case 75: p->decay = v; break; case 70: p->sustain = v; break; case 72: p->release = v; break;
            case 74: p->cutoff = v; break; case 71: p->reso = v; break; case 24: p->env = v; break; case 25: p->fdecay = v; break;
            case 26: p->detune = v; break; case 27: p->width = v; break; case 28: p->track = v; break; case 7: p->level = v; break;
            case 85: if (ch == 1u) f->pad_pump = v; else f->pluck_pump = v; break;
            default: break;
            }
        } else if (ch == 3u) switch (d1) {
            case 20: f->ls.beats = (float)(d2 ? d2 : 1u); break;
            case 21: f->ls.tune = (float)d2; break;
            case 7: f->ls.level = v; break;
            case 85: f->lift_pump = v; break;
            default: break;
        }
    }
}

static int q7(float v) { int x = (int)(v * 127.0f + 0.5f); return x < 0 ? 0 : x > 127 ? 127 : x; }
int floor_get(const floor_t *f, uint32_t ch, uint32_t cc)
{
    static const int8_t PART[16] = {1, 4, 5, 3, -1, -1, -1, -1, -1, 2, -1, -1, -1, -1, -1, -1};
    if (ch > 15u || PART[ch] < 0) return -1;
    if (cc == 91u) return q7(f->rev[PART[ch]]);
    if (cc == 94u) return q7(f->del[PART[ch]]);
    if (ch == 9u) switch (cc) {
        case 20: return (int)f->ks.tune; case 21: return q7(f->ks.punch); case 22: return q7(f->ks.click);
        case 23: return q7(f->ks.drive); case 24: return q7(f->ks.tail); case 7: return q7(f->ks.level);
        case 11: return q7(f->tops_level * 0.8f); case 86: return q7(f->pump_time);
        case 87: { int b = (int)(f->bpm + 0.5f) - 60; return b < 0 ? 0 : b > 127 ? 127 : b; }
        case 88: return q7(f->fx.size); case 89: return q7(f->fx.feedback); case 90: return f->fx.div;
        case 13: return q7(f->ts.d[f->ts.sel].tune); case 14: return q7(f->ts.d[f->ts.sel].decay);
        case 15: return q7(f->ts.d[f->ts.sel].level); case 16: return q7(f->ts.d[f->ts.sel].pan);
        default: return -1;
    }
    if (ch == 0u) switch (cc) {
        case 74: return q7(f->bs.cutoff); case 71: return q7(f->bs.reso); case 24: return q7(f->bs.env);
        case 75: return q7(f->bs.decay); case 23: return q7(f->bs.drive); case 25: return q7(f->bs.sub);
        case 26: return q7(f->bs.mix); case 5: return q7(f->bs.glide); case 7: return q7(f->bs.level);
        case 72: return q7(f->bs.release); case 85: return q7(f->bass_pump);
        default: return -1;
    }
    if (ch == 1u || ch == 2u) {
        const poly_set_t *p = ch == 1u ? &f->pads : &f->plucks;
        switch (cc) {
        case 73: return q7(p->attack); case 75: return q7(p->decay); case 70: return q7(p->sustain); case 72: return q7(p->release);
        case 74: return q7(p->cutoff); case 71: return q7(p->reso); case 24: return q7(p->env); case 25: return q7(p->fdecay);
        case 26: return q7(p->detune); case 27: return q7(p->width); case 28: return q7(p->track); case 7: return q7(p->level);
        case 85: return q7(ch == 1u ? f->pad_pump : f->pluck_pump);
        default: return -1;
        }
    }
    switch (cc) {                            /* the lift */
        case 20: return (int)f->ls.beats > 127 ? 127 : (int)f->ls.beats; case 21: return (int)f->ls.tune;
        case 7: return q7(f->ls.level); case 85: return q7(f->lift_pump);
        default: return -1;
    }
}

static floor_t *side_f;
static void side_job(uint32_t m)             /* the lift, the pad and the pluck: on either core */
{
    floor_t *f = side_f;
    lift_render(&f->lift, &f->ls, f->bpm, f->sl[0], f->sl[1], m);
    poly_render(&f->pad, &f->pads, f->sl[2], f->sl[3], m);
    poly_render(&f->pluck, &f->plucks, f->sl[4], f->sl[5], m);
}

void floor_render(floor_t *f, float *l, float *r, uint32_t n)
{
    const float dt = 1.0f / f->rate, hold = 0.035f, tau = 0.03f + 0.2f * f->pump_time;
    const float ks = 1.0f - fm_expf(-dt / 0.002f), krel = 1.0f - fm_expf(-dt / 0.15f);
    while (n) {
        uint32_t m = n > FLOOR_CHUNK ? FLOOR_CHUNK : n, i;
        float kb[FLOOR_CHUNK], sb[FLOOR_CHUNK], bb[FLOOR_CHUNK], tl[FLOOR_CHUNK], tr[FLOOR_CHUNK];
        float rl[FLOOR_CHUNK], rr[FLOOR_CHUNK], dl[FLOOR_CHUNK], dr[FLOOR_CHUNK];
        float *const ll = f->sl[0], *const lr = f->sl[1], *const pl = f->sl[2], *const pr = f->sl[3], *const ql = f->sl[4], *const qr = f->sl[5];
        int away;
        const float kside = 1.0f - fm_expf(-dt * 6.2831853f * 250.0f);
        float shape = f->pump_t < hold ? 1.0f : fm_expf(-(f->pump_t - hold) / tau), want = 1.0f - f->bass_pump * f->pump_v * shape, wantl = 1.0f - f->lift_pump * f->pump_v * shape,
              wantp = 1.0f - f->pad_pump * f->pump_v * shape, wantq = 1.0f - f->pluck_pump * f->pump_v * shape;
        side_f = f;
        away = f->fork && f->join && f->fork(side_job, m);
        kick_render(&f->kick, &f->ks, kb, m);
        bass_render(&f->bass, &f->bs, sb, bb, m);
        tops_render(&f->tops, &f->ts, tl, tr, m);
        for (i = 0; i < m; i++) { tl[i] *= f->tops_level; tr[i] *= f->tops_level; }
        if (!away || f->join() != 0) side_job(m);
        for (i = 0; i < m; i++) {                                    /* each part under the pump, and what it sends on */
            float c;
            f->bass_g += (want - f->bass_g) * ks; f->lift_g += (wantl - f->lift_g) * ks;
            f->pad_g += (wantp - f->pad_g) * ks; f->pluck_g += (wantq - f->pluck_g) * ks;
            sb[i] = (sb[i] + bb[i]) * f->bass_g; ll[i] *= f->lift_g; lr[i] *= f->lift_g;
            pl[i] *= f->pad_g; pr[i] *= f->pad_g; ql[i] *= f->pluck_g; qr[i] *= f->pluck_g;
            c = kb[i] * f->rev[0] + sb[i] * f->rev[1];
            rl[i] = c + tl[i] * f->rev[2] + ll[i] * f->rev[3] + pl[i] * f->rev[4] + ql[i] * f->rev[5];
            rr[i] = c + tr[i] * f->rev[2] + lr[i] * f->rev[3] + pr[i] * f->rev[4] + qr[i] * f->rev[5];
            c = kb[i] * f->del[0] + sb[i] * f->del[1];
            dl[i] = c + tl[i] * f->del[2] + ll[i] * f->del[3] + pl[i] * f->del[4] + ql[i] * f->del[5];
            dr[i] = c + tr[i] * f->del[2] + lr[i] * f->del[3] + pr[i] * f->del[4] + qr[i] * f->del[5];
        }
        {                                                            /* the screen's meters: each part's peak in this chunk */
            static const float K[6] = {1.3f, 1.8f, 2.2f, 6.0f, 4.0f, 3.0f};
            const float *src[6] = {kb, sb, tl, pl, ql, ll};
            const float fall = fm_expf(-(float)m * dt / 0.12f);
            int p;
            for (p = 0; p < 6; p++) {
                float pk = 0.0f, a;
                for (i = 0; i < m; i++) { a = src[p][i] < 0.0f ? -src[p][i] : src[p][i]; if (a > pk) pk = a; }
                pk *= K[p]; if (pk > 1.0f) pk = 1.0f;
                if (pk < 0.0005f) pk = 0.0f;
                f->meter[p] = pk > f->meter[p] ? pk : f->meter[p] * fall < 0.0005f ? 0.0f : f->meter[p] * fall;
            }
        }
        fx_render(&f->fx, f->bpm, rl, rr, dl, dr, m);
        for (i = 0; i < m; i++) {
            float x, y, a, t;
            float sd;
            x = kb[i] + sb[i];
            y = x + tr[i] + lr[i] + pr[i] + qr[i] + rr[i] + dr[i]; x += tl[i] + ll[i] + pl[i] + ql[i] + rl[i] + dl[i];
            sd = (x - y) * 0.5f;                                   /* the low end of what differs between the speakers goes (two high-passes at 250 Hz: 20 dB down by 80 Hz) */
            f->side1 += (sd - f->side1) * kside; a = sd - f->side1;   /* (two high-passes on the difference, as ANTHEM does) */
            f->side2 += (a - f->side2) * kside; a -= f->side2;
            t = (x + y) * 0.5f; x = t + a; y = t - a;
            x *= 0.62f; y *= 0.62f;                                /* room over the parts: a clap on a kick does not reach the limiter */
            a = x < 0.0f ? -x : x; if (y > a) a = y; if (-y > a) a = -y;
            t = a > 0.94f ? 0.94f / a : 1.0f;                      /* the limiter: down at once, back over 150 ms */
            if (t < f->lim) f->lim = t; else f->lim += (t - f->lim) * krel;
            if (f->lim < f->lim_min) f->lim_min = f->lim;
            l[i] = x * f->lim; r[i] = y * f->lim;
        }
        f->pump_t += (float)m * dt;
        l += m; r += m; n -= m;
    }
}
