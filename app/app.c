/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal (the template this began as)
 * Copyright (C) 2026 Alex Trzyna */
/* FLOOR's app: six parts played over MIDI (dsp/floor.c), a panel with a button a part and six knobs each, one saved
 * kit, the room on the screen. It began as fm1-base's template app, whose handling of the keys, the octave, MIDI and the
 * screen reader it keeps. Part of the unity build (device/unity.c, host/plat_host.c), after the platform:
 * gfx.c and announce.c are in scope. */
#include "fastmath.h"
#include "dsp/floor.h"

#define SET_MAGIC 0x464C5231u            /* "FLR1": FLOOR's section of the shared block (shared.h); anything else: defaults */
typedef struct {
    uint32_t magic;
    int8_t octave;                       /* -2 .. +2 */
    uint8_t part;                        /* the part the panel is on: 0 KICK 1 BASS 2 TOPS 3 PAD 4 PLUCK 5 LIFT */
    uint8_t ble_off;                     /* Bluetooth switched off (REC held); 0, the default: on */
    uint8_t rsv[1];
} settings_t;
#include "shared.h"

/* ------------------------------------------------------------ the panel --- */
/* a button a part; the six knobs (K1 K2 K3 / K4 SELECT ALGO) its controls, as MIDI controllers on its channel */
typedef struct { uint8_t cc, step; const char *name; } knob_t;
static const uint8_t PART_CH[6] = {9, 0, 9, 1, 2, 3}, PART_BTN[6] = {B_HOME, B_ENV, B_LFO, B_FX, B_ARP, B_EDIT};
#define CC_DRUM 12u                      /* (the tops' first knob: which drum the next four are for) */
static const knob_t KNOB[6][6] = {
    {{20, 1, "TUNE"}, {21, 2, "PUNCH"}, {22, 2, "CLICK"}, {23, 2, "DRIVE"}, {24, 2, "TAIL"}, {7, 2, "LEVEL"}},
    {{74, 2, "CUTOFF"}, {71, 2, "RESO"}, {24, 2, "ENV"}, {75, 2, "DECAY"}, {26, 2, "SQUARE"}, {7, 2, "LEVEL"}},
    {{CC_DRUM, 1, "DRUM"}, {13, 2, "TUNE"}, {14, 2, "DECAY"}, {15, 2, "LEVEL"}, {16, 2, "PAN"}, {11, 2, "ALL"}},
    {{74, 2, "CUTOFF"}, {73, 2, "ATTACK"}, {72, 2, "RELEASE"}, {26, 2, "DETUNE"}, {91, 2, "REVERB"}, {7, 2, "LEVEL"}},
    {{74, 2, "CUTOFF"}, {75, 2, "DECAY"}, {24, 2, "ENV"}, {71, 2, "RESO"}, {94, 2, "ECHO"}, {7, 2, "LEVEL"}},
    {{20, 1, "LENGTH"}, {21, 1, "TUNE"}, {91, 2, "REVERB"}, {94, 2, "ECHO"}, {85, 2, "PUMP"}, {7, 2, "LEVEL"}},
};
static const uint8_t DRUM_NOTE[7] = {42, 46, 39, 38, 51, 49, 70};
static const char *const DRUM_NAME[7] = {"HAT", "OPEN HAT", "CLAP", "SNARE", "RIDE", "CRASH", "SHAKER"};
static const uint8_t LIFT_NOTE[5] = {60, 62, 64, 65, 67};
static const uint8_t ENC_KNOB[6] = {EN_K1, EN_K2, EN_K3, EN_K4, EN_SELECT, EN_ALGO};
static uint8_t kit_dirty;
static uint32_t panel_at;                /* a part chosen or a knob turned: its six controls show for a while */

/* the kit: every control of every part, as it is now. Kept in FLOOR's section of the shared block after the settings */
#define KIT_MAGIC 0x464C4B31u            /* "FLK1" */
#define SH_KIT (SH_FLOOR + 16u)
typedef struct { uint32_t magic; uint8_t cc[5][120]; uint8_t drum[7][4]; } kit_t;   /* 0xFF: no such control */
static const uint8_t KIT_CH[5] = {0, 1, 2, 3, 9};
static kit_t kit;
static settings_t set;
static uint8_t set_dirty;                /* changed since the last save: SAVE is lit */

static const char *const PART_NAME[6] = {"KICK", "BASS", "TOPS", "PAD", "PLUCK", "LIFT"};
/* the controls by their names in plat.h, in its order */
static const char *const BTN_NAME[NB] = {"FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ",
                                         "PLAY", "REC", "OCT-", "OCT+"};
static const char *const ENC_NAME[NE] = {"SELECT", "ALGO", "PRESET", "K1", "K2", "K3", "K4"};

/* ------------------------------------------------------------------ voice --- */
/* one voice, the last note wins; the main loop and MIDI in set it, the audio interrupt plays it */
static volatile int32_t voice_note = -1;     /* MIDI note, -1 = released */
static volatile float voice_vel = 1.0f;      /* the note's velocity, 0..1 */
static float gain_now;                       /* glides to MASTER: no step at a block's edge */
static PLAT_POOL floor_t engine;        /* (the reverb's and the echo's lines: too big for plain RAM) */
static uint32_t frames_now, clk_at[24], clk_n;   /* a MIDI clock: when its last 24 ticks came */
static volatile uint8_t stats_req;
static uint32_t kicks;                       /* kicks played (a test reads it) */
/* the keys' notes (the main loop's) wait here for the audio interrupt, which alone talks to the engine */
static volatile uint32_t evq[64];
static volatile uint32_t ev_w, ev_r;
static void ev_put(uint32_t st, uint32_t d1, uint32_t d2)
{
    uint32_t w = ev_w;
    if (((w + 1u) & 63u) == ev_r) return;
    evq[w] = st | d1 << 8 | d2 << 16;
    ev_w = (w + 1u) & 63u;
}
static volatile uint32_t midi_last, midi_last_port, midi_count;   /* the last message in (shown), and how many */
static void midi_in(void)                    /* audio interrupt: the packets that came in */
{
    uint32_t pkt;
    int port;
    while (ev_r != ev_w) {
        uint32_t e = evq[ev_r];
        ev_r = (ev_r + 1u) & 63u;
        if ((e & 0xFFu) == 0x99u && ((e >> 8) & 0x7Fu) == 36u && ((e >> 16) & 0x7Fu)) kicks++;
        floor_midi(&engine, e & 0xFFu, (e >> 8) & 0x7Fu, (e >> 16) & 0x7Fu);
    }
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24;
        if (st == 0xF8u) {                   /* a clock: a beat is the 24 ticks to this one */
            uint32_t i = clk_n % 24u;
            if (clk_n >= 24u && frames_now != clk_at[i]) floor_tempo(&engine, 60.0f * 44117.6f / (float)(frames_now - clk_at[i]));
            clk_at[i] = frames_now;
            clk_n++;
        }
        if (st != 0xF8u && st != 0xFEu) {    /* (clock and active sensing would flood the screen) */
            midi_last = pkt;
            midi_last_port = (uint32_t)port;
            midi_count++;
        }
        if (st == 0x99u && d2 && (d1 == 36u || d1 == 35u)) kicks++;
        if ((st & 0xF0u) == 0xB0u && d1 == 119u) stats_req = 1;   /* the load, for a script */
        else if (st < 0xF0u)
            floor_midi(&engine, st, d1, d2 & 0x7Fu);
    }
}

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i;
    float l[FLOOR_CHUNK], r[FLOOR_CHUNK];
    float gain = (float)master_q12 / 4096.0f * 8300000.0f;   /* MASTER, read once a block */
    midi_in();
    frames_now += n;
    while (n) {
        uint32_t m = n > FLOOR_CHUNK ? FLOOR_CHUNK : n;
        floor_render(&engine, l, r, m);
        for (i = 0; i < m; i++) {
            gain_now += (gain - gain_now) * 0.004f;              /* ~5 ms: turning MASTER does not click */
            lr[2 * i] = (int32_t)(l[i] * gain_now);
            lr[2 * i + 1] = (int32_t)(r[i] * gain_now);
        }
        lr += 2 * m; n -= m;
    }
}

void app_panic(void)
{
    voice_note = -1;
    ev_put(0xB0u, 123u, 0u);
}

/* --------------------------------------------------------------- settings --- */
static void settings_defaults(void)
{
    set.magic = SET_MAGIC;
    set.octave = 0;
    set.part = 0;
    set.ble_off = 0;
}

static void settings_load(void)          /* the saved settings, or the defaults when there are none or they are wrong */
{
    sh_get(SH_FLOOR, &set, sizeof set);
    if (set.magic != SET_MAGIC
        || set.octave < -2 || set.octave > 2 || set.part > 5u || set.ble_off > 1u)
        settings_defaults();
}

static void kit_capture(void)                /* the engine's controls, as they are now */
{
    uint32_t c, cc, d;
    kit.magic = KIT_MAGIC;
    for (c = 0; c < 5u; c++)
        for (cc = 0; cc < 120u; cc++) {
            int v = KIT_CH[c] == 9u && cc >= 12u && cc <= 16u ? -1 : floor_get(&engine, KIT_CH[c], cc);
            kit.cc[c][cc] = v < 0 ? 0xFFu : (uint8_t)v;
        }
    for (d = 0; d < 7u; d++) {
        const drum_set_t *x = &engine.ts.d[d];
        kit.drum[d][0] = (uint8_t)(x->tune * 127.0f + 0.5f); kit.drum[d][1] = (uint8_t)(x->decay * 127.0f + 0.5f);
        kit.drum[d][2] = (uint8_t)(x->level * 127.0f + 0.5f); kit.drum[d][3] = (uint8_t)(x->pan * 127.0f + 0.5f);
    }
}
static void kit_load(void)                   /* app_init: the saved kit into the engine (nothing saved: the defaults stay) */
{
    uint32_t c, cc, d, k;
    sh_get(SH_KIT, &kit, sizeof kit);
    if (kit.magic != KIT_MAGIC) return;
    for (c = 0; c < 5u; c++)
        for (cc = 0; cc < 120u; cc++)
            if (kit.cc[c][cc] <= 127u && floor_get(&engine, KIT_CH[c], cc) >= 0 && !(KIT_CH[c] == 9u && cc >= 12u && cc <= 16u))
                floor_midi(&engine, 0xB0u | KIT_CH[c], cc, kit.cc[c][cc]);
    for (d = 0; d < 7u; d++) {
        drum_set_t *x = &engine.ts.d[d];
        float *f[4] = {&x->tune, &x->decay, &x->level, &x->pan};
        for (k = 0; k < 4u; k++) if (kit.drum[d][k] <= 127u) *f[k] = (float)kit.drum[d][k] * (1.0f / 127.0f);
    }
}
static int knob_get(uint32_t i)              /* knob i of the part on the panel: its value as MIDI has it */
{
    const knob_t *k = &KNOB[set.part][i];
    if (k->cc == CC_DRUM && set.part == 2u) return engine.ts.sel;
    return floor_get(&engine, PART_CH[set.part], k->cc);
}
static float knob_frac(uint32_t i)           /* the same, 0..1 of its range */
{
    const knob_t *k = &KNOB[set.part][i];
    float v = (float)knob_get(i);
    if (set.part == 2u && k->cc == CC_DRUM) return v * (1.0f / 6.0f);
    if (set.part == 0u && k->cc == 20u) return (v - 24.0f) * (1.0f / 24.0f);
    if (set.part == 5u && k->cc == 20u) return v > 64.0f ? 1.0f : v * (1.0f / 64.0f);
    return v * (1.0f / 127.0f);
}
static int side_fork(void (*fn)(uint32_t), uint32_t arg) { return plat_cpu2_on() && plat_cpu2_run(fn, arg); }
static int side_join(void) { return plat_cpu2_wait(); }
void app_init(void)
{
    settings_load(); floor_init(&engine, 44117.6f);
    kit_load(); kit_dirty = 0;
    engine.fork = side_fork; engine.join = side_join;
    plat_cpu2_set(1);                        /* (it failing: one core, the same sound) */
}

/* --------------------------------------------------------------------- UI --- */
static struct {
    char msg[2][24];                     /* a short message over the header */
    uint32_t msg_until;
    uint32_t keys, btn;                  /* held at the last input */
    uint8_t vel[NKEYS], prs[NKEYS];      /* each key's last velocity, and its pressure while held */
    uint8_t kch[NKEYS], knote[NKEYS];    /* what each held key plays: its channel and note (the part may change under it) */
    int32_t last_key;                    /* the key pressed last: its numbers in the header */
    uint8_t looking;                     /* Bluetooth MIDI devices: REC pressed, the scan's list up (lib/btdev) */
    uint32_t rec_t;                      /* REC went down (0: not held, or its hold already acted) */
    int32_t turns[NE];                   /* detents since boot, per encoder */
    uint32_t turned_at[NE];              /* when each was last turned: it shows lit for a moment */
    uint8_t redraw;
} ui;

static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

static void int_text(int32_t v, char *b)     /* signed, no padding */
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++)
        ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++)
        ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1300u;
    ui.redraw = 1;
    if (ann_on()) {                          /* and to a screen reader (announce.c, fm1-reader) */
        t[0] = 0;
        text_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) {
            text_cat(t, " ");
            text_cat(t, ui.msg[1]);
        }
        ann_say(t, 0, ANN_NOW);
    }
}

static void octave_text(char *t)
{
    t[0] = set.octave < 0 ? '-' : '+';
    t[1] = (char)('0' + (set.octave < 0 ? -set.octave : set.octave));
    t[2] = 0;
}

/* a screen reader that has just started listening (or asks) hears the whole screen */
static void speak(void)
{
    char t[96], o[4];
    if (ann_on() && ann_where()) {
        octave_text(o);
        t[0] = 0;
        text_cat(t, APP_NAME ". OCTAVE ");
        text_cat(t, o);
        text_cat(t, ". PART ");
        text_cat(t, PART_NAME[set.part]);
        if (midi_count) {                    /* the last MIDI message in, as the screen shows it */
            static const char *const PORT[NPORTS] = {"USB", "BLE", "TRS"};
            static const char HEX[] = "0123456789ABCDEF";
            uint32_t m = midi_last, b;
            char h[10];
            for (b = 0; b < 3u; b++) {
                uint32_t v = (m >> (8u + 8u * b)) & 0xFFu;
                h[3 * b] = HEX[v >> 4];
                h[3 * b + 1] = HEX[v & 15u];
                h[3 * b + 2] = b < 2u ? ' ' : 0;
            }
            text_cat(t, ". MIDI IN ");
            text_cat(t, midi_last_port < NPORTS ? PORT[midi_last_port] : "");
            text_cat(t, " ");
            text_cat(t, h);
        }
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

static void note_name(int32_t note, char *b)
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char o[12];
    b[0] = 0;
    text_cat(b, N[note % 12]);
    int_text(note / 12 - 1, o);
    text_cat(b, o);
}

static void octave_step(int32_t d)
{
    int32_t o = clamp(set.octave + d, -2, 2);
    char t[4];
    if (o == set.octave)
        return;
    voice_note = -1;                         /* a key held across the change would not find its note off */
    set.octave = (int8_t)o;
    set_dirty = 1;
    octave_text(t);
    app_say("OCTAVE", t);
}

int template_ble_off(void) { return set.ble_off; }

/* REC held a second: Bluetooth off or on (kept with the settings, so it stays so at the next power-on) */
static void ble_toggle(void)
{
    set.ble_off = (uint8_t)!set.ble_off;
    set_dirty = 1;
    plat_ble_enable(!set.ble_off);
    app_say("BLUETOOTH", set.ble_off ? "OFF" : "ON");
}

/* REC: a Bluetooth MIDI device (FM1B_BLE_CENTRAL, lib/btdev): look for devices, then connect to the one ALGORITHM
 * picks, then let it go */
static void ble_device_say(void)
{
    char name[21];
    if (btdev_found(btdev_pick(), name, 0))
        app_say("DEVICE", name);
    else
        app_say("BLE", "SCANNING");
}
static void ble_device_button(void)
{
    int ev;
    if (!btdev_busy() && !ui.looking) {
        ui.looking = 1;
        app_say("BLE", "SCANNING");
        return;
    }
    ev = btdev_save();
    ui.looking = 0;
    app_say(ev == BTDEV_CONNECTING ? btdev_word(ev) : "BLE", ev == BTDEV_CONNECTING ? btdev_name() : btdev_word(ev));
}

static void part_set(int32_t p)              /* the panel goes to a part (0..5) */
{
    p = clamp(p, 0, 5);
    panel_at = plat_ms() ? plat_ms() : 1u;
    ui.redraw = 1;
    if ((uint32_t)p == set.part) return;
    set.part = (uint8_t)p;
    app_say("PART", PART_NAME[p]);
}
static void knob_turn(uint32_t i, int32_t e)  /* knob i of the part, e detents */
{
    const knob_t *k = &KNOB[set.part][i];
    const uint32_t ch = PART_CH[set.part];
    char a[24] = "", t[12];
    int32_t v = knob_get(i), hi = 127, lo = 0, was = v;
    if (v < 0) return;
    if (set.part == 2u && k->cc == CC_DRUM) hi = 6;
    if (set.part == 0u && k->cc == 20u) { lo = 24; hi = 48; }
    if (set.part == 5u && k->cc == 20u) { lo = 1; hi = 64; }
    v = clamp(v + e * (int32_t)k->step, lo, hi);
    panel_at = plat_ms() ? plat_ms() : 1u;
    if (v == was) return;
    if (set.part == 2u && k->cc == CC_DRUM) {            /* which drum: not a sound's setting */
        ev_put(0xB9u, CC_DRUM, DRUM_NOTE[v]);
        app_say("DRUM", DRUM_NAME[v]);
        return;
    }
    ev_put(0xB0u | ch, k->cc, (uint32_t)v);
    kit_dirty = 1;
    text_cat(a, set.part == 2u && k->cc != 11u ? DRUM_NAME[engine.ts.sel] : PART_NAME[set.part]);
    text_cat(a, " "); text_cat(a, k->name);
    int_text(v, t);
    app_say(a, t);
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k;
    int32_t e;
    touch_poll();                            /* the sensed keys' presses, velocities and pressure */
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {            /* the keys play the part on the panel */
        uint32_t bit = 1u << k, v;
        if ((keys & bit) && !(ui.keys & bit)) {
            const uint32_t p = set.part, ch = PART_CH[p];
            int32_t note = p == 0u ? 36 : p == 2u ? DRUM_NOTE[k % 7u] : p == 5u ? LIFT_NOTE[k % 5u]
                           : (p == 1u ? 29 : 53) + (int32_t)k + 12 * set.octave;   /* key 0: F1 for the bass, F3 for the pad and the pluck */
            v = touch_vel(k);
            ui.vel[k] = (uint8_t)v;
            ui.prs[k] = 0;
            ui.last_key = (int32_t)k;
            ui.kch[k] = (uint8_t)ch; ui.knote[k] = (uint8_t)(note & 127);
            if (p == 2u && engine.ts.sel != (int)(k % 7u)) {   /* a drum played is the drum the knobs are for */
                ev_put(0xB9u, CC_DRUM, (uint32_t)note);
                panel_at = plat_ms() ? plat_ms() : 1u;
            }
            if (p == 1u || p == 3u || p == 4u) { voice_vel = (float)v / 127.0f; voice_note = note; }
            ev_put(0x90u | ch, (uint32_t)note & 127u, v ? v : 1u);
            plat_midi_send(0x09u | (0x90u | ch) << 8 | ((uint32_t)note & 127u) << 16 | v << 24, TO_USB | TO_BLE);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            ui.prs[k] = 0;
            if (voice_note == (int32_t)ui.knote[k]) voice_note = -1;
            ev_put(0x80u | ui.kch[k], ui.knote[k], 0u);
            plat_midi_send(0x08u | (0x80u | ui.kch[k]) << 8 | (uint32_t)ui.knote[k] << 16, TO_USB | TO_BLE);
        } else if ((keys & bit) && touch_pressure(k) != ui.prs[k]) {   /* pressure: poly aftertouch out */
            ui.prs[k] = touch_pressure(k);
            plat_midi_send(0x0Au | (0xA0u | ui.kch[k]) << 8 | (uint32_t)ui.knote[k] << 16 | (uint32_t)ui.prs[k] << 24, TO_USB | TO_BLE);
        }
    }
    for (k = 0; k < NB; k++) {               /* a button pressed: its name, and what it does here */
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;
        if (k == B_OCTDN)
            octave_step(-1);
        else if (k == B_OCTUP)
            octave_step(1);
        else if (k == B_REC && FM1B_BLE)
            ui.rec_t = plat_ms();                /* a press: on release (a hold switches Bluetooth) */
        else if (k == B_HOME || k == B_ENV || k == B_LFO || k == B_FX || k == B_ARP || k == B_EDIT) {
            uint32_t p;
            for (p = 0; p < 6u; p++) if (PART_BTN[p] == k) part_set((int32_t)p);
        } else if (k == B_SAVE) {
            kit_capture();
            sh_set(SH_FLOOR, &set, sizeof set);
            sh_set(SH_KIT, &kit, sizeof kit);
            if (sh_commit() == 0) {            /* the block whole: ANTHEM's section as it was */
                set_dirty = 0; kit_dirty = 0;
                app_say("SAVED", "KIT");
            } else {
                app_say("SAVE", "FAILED");
            }
        } else {
            app_say("BUTTON", BTN_NAME[k]);
        }
    }
    if (FM1B_BLE && ui.rec_t) {             /* REC: held a second, Bluetooth on / off; a press, a device */
        if (btn >> B_REC & 1u) {
            if (plat_ms() - ui.rec_t >= 1000u) {
                ui.rec_t = 0;
                ble_toggle();
            }
        } else {
            ui.rec_t = 0;
            if (FM1B_BLE_CENTRAL && !set.ble_off)
                ble_device_button();
            else
                app_say("BUTTON", "REC");
        }
    }
    for (k = 0; k < NE; k++) {               /* an encoder turned: its count; PRESET also changes the wave */
        char t[12];
        if ((e = plat_enc((int)k)) == 0)
            continue;
        ui.turns[k] += e;
        ui.turned_at[k] = plat_ms();
        ui.redraw = 1;
        if (k == EN_ALGO && FM1B_BLE_CENTRAL && ui.looking) {
            btdev_choose(btdev_pick() + e);
            ble_device_say();
        } else if (k == EN_PRESET) {
            part_set((int32_t)set.part + (e > 0 ? 1 : -1));
        } else {
            uint32_t i;
            for (i = 0; i < 6u; i++) if (ENC_KNOB[i] == k) knob_turn(i, e);
            (void)t;
        }
    }
    if (keys != ui.keys || btn != ui.btn)
        ui.redraw = 1;
    ui.keys = keys;
    ui.btn = btn;
    plat_glow(1);                            /* the unlit buttons glow, readable in the dark */
    plat_leds(btn | (set_dirty || kit_dirty ? 1u << B_SAVE : 0u) | 1u << PART_BTN[set.part], keys);   /* SAVE lit: something to save; the part's button lit */
}

void app_input_only(void) { input(); }



static void draw(void)
{
    char t[24];
    int32_t note = voice_note;
    uint32_t i, now = plat_ms(), pct = plat_master() * 100u / 4096u;
    static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS;
    /* the header: the name and the note, or a message for a moment */
    cv_begin(240, 32, C_BLACK);
    if (now < ui.msg_until) {
        int32_t x = cv_text(10, 6, &FONT_B, ui.msg[0], C_WHITE);
        cv_text(x + 8, 6, &FONT_B, ui.msg[1], C_HI);
    } else {
        int32_t x = cv_text(10, 6, &FONT_B, APP_NAME, C_WHITE);
        x = cv_text(x + 8, 10, &FONT_XS, PART_NAME[set.part], C_AMB);   /* the part the panel is on */
        if (FM1B_BLE)                        /* Bluetooth: grey while it waits, lit while a computer is connected */
            x = cv_text(x + 8, 10, &FONT_XS, "BLE", plat_ble_connected() ? C_HI : C_DIM);
        if (FM1B_BLE_CENTRAL)                /* a Bluetooth MIDI device: lit while connected */
            cv_text(x + 6, 10, &FONT_XS, "DEV", plat_ble_device() == BLE_DEV_READY ? C_HI : C_DIM);
        if (note >= 0) {                     /* the note, and the last key's velocity and pressure */
            int32_t x;
            note_name(note, t);
            x = 230 - text_w(&FONT_B, t);
            cv_text(x, 6, &FONT_B, t, C_HI);
            if (ui.keys >> ui.last_key & 1u) {
                char n[24] = "V ";
                int_text(ui.vel[ui.last_key], t);
                text_cat(n, t);
                text_cat(n, "  P ");
                int_text(ui.prs[ui.last_key], t);
                text_cat(n, t);
                cv_text(x - 12 - text_w(&FONT_XS, n), 10, &FONT_XS, n, C_GRAY);
            }
        }
    }
    cv_blit(0, 0);
    (void)BTN_NAME; (void)ENC_NAME; (void)WK; (void)BK; (void)i;
    /* under the room: the tempo, the last MIDI message in and where from, the volume */
    cv_begin(240, 26, C_BLACK);
    int_text((int32_t)(engine.bpm + 0.5f), t);
    cv_text(4, 8, &FONT_XS, "BPM", C_GRAY);
    cv_text(30, 8, &FONT_XS, t, C_HI);
    if (midi_count) {
        static const char *const PORT[NPORTS] = {"USB", "BLE", "TRS"};
        static const char HEX[] = "0123456789ABCDEF";
        uint32_t m = midi_last, b;
        char h[12];
        for (b = 0; b < 3u; b++) {
            uint32_t v = (m >> (8u + 8u * b)) & 0xFFu;
            h[3 * b] = HEX[v >> 4];
            h[3 * b + 1] = HEX[v & 15u];
            h[3 * b + 2] = b < 2u ? ' ' : 0;
        }
        cv_text(66, 8, &FONT_XS, midi_last_port < NPORTS ? PORT[midi_last_port] : "", C_HI);
        cv_text(94, 8, &FONT_XS, h, C_WHITE);
    }
    cv_text(178, 8, &FONT_XS, "VOL", C_GRAY);
    int_text((int32_t)pct, t);
    text_cat(t, "%");
    cv_text(204, 8, &FONT_XS, t, C_HI);
    cv_blit(0, 166);
}

/* ------------------------------------------------------------ the room --- */
/* The screen is a dance floor running to the horizon. The kick is the sun on it, and sends a bright line down the
 * floor a beat long; the bass is a skyline; the tops are sparks in the sky; the pad a dome over the horizon (it
 * dips with the pump); the pluck two beams; the lift a line climbing the picture. */
static struct {
    float phase;                             /* the floor's lines, tiles moved so far (one a beat) */
    uint32_t drawn_at, rng;
    uint8_t active, sunbig, wave, skyon, sparkon, domeon, beamon, lifton, floor_on;
} scr;
#define ROOM_HZ 44
static void room_draw(const float *m, float age, float rise, int32_t at_y)
{
    static const uint8_t SKY[24] = {6, 12, 4, 13, 9, 5, 11, 7, 14, 8, 0, 0, 0, 0, 9, 13, 6, 11, 4, 12, 8, 14, 5, 10};
    const int32_t H = 129 - ROOM_HZ;
    float zw = age * engine.bpm * (1.0f / 60.0f);
    int32_t i, r, sy;
    cv_begin(240, 130, C_BLACK);
    for (i = 0; i < 40.0f * m[2]; i++) {     /* the tops */
        scr.rng = scr.rng * 1664525u + 1013904223u;
        cv_pset((int32_t)(scr.rng >> 8) % 240, 2 + (int32_t)(scr.rng >> 20) % (ROOM_HZ - 6), C_WHITE);
    }
    if (m[3] > 0.02f) {                      /* the pad */
        float ry = 6.0f + 34.0f * m[3];
        for (i = -100; i <= 100; i += 2) {
            float u = (float)i * 0.01f;
            cv_pset(120 + i, ROOM_HZ - (int32_t)(ry * fm_sqrtf(1.0f - u * u)), C_GRAY);
        }
    }
    r = 10 + (int32_t)(10.0f * m[0]);        /* the kick: below the horizon until the boot screen lets it up */
    sy = ROOM_HZ - 20 + (int32_t)((1.0f - rise) * 34.0f);
    {
        int32_t x = r, y = 0, e = 1 - r;
        uint16_t c = m[0] > 0.02f ? C_WHITE : C_GRAY;
        while (x >= y) {
            static const int8_t SX[8] = {1, 1, -1, -1, 1, 1, -1, -1}, SY[8] = {1, -1, 1, -1, 1, -1, 1, -1};
            int32_t k;
            for (k = 0; k < 8; k++) {
                int32_t px = 120 + SX[k] * (k < 4 ? x : y), py = sy + SY[k] * (k < 4 ? y : x);
                if (py < ROOM_HZ && py >= 0) cv_pset(px, py, c);
            }
            y++;
            if (e < 0) e += 2 * y + 1; else { x--; e += 2 * (y - x) + 1; }
        }
    }
    for (i = 0; i < 24; i++) {               /* the bass */
        int32_t h = (int32_t)((float)SKY[i] * m[1] * 1.3f);
        if (SKY[i] && h > 0) cv_rect(i * 10 + 1, ROOM_HZ - h, 7, h, C_AMB);
    }
    if (m[4] > 0.02f) {                      /* the pluck */
        int32_t dx = (int32_t)(30.0f * m[4]), dy = (int32_t)(26.0f * m[4]);
        cv_line(50, ROOM_HZ, 50 - dx, ROOM_HZ - dy, C_HI);
        cv_line(190, ROOM_HZ, 190 + dx, ROOM_HZ - dy, C_HI);
    }
    scr.wave = 0;
    for (i = -8; i <= 8; i++)                /* the floor: lines to the horizon, and across it (they run toward us) */
        cv_line(120 + i * 6, ROOM_HZ, 120 + i * 6 + (int32_t)((float)(i * 40) * rise), ROOM_HZ + (int32_t)((float)H * rise), C_LINE);
    for (i = 0; i < 9; i++) {
        float z = ((float)i + scr.phase) * (1.0f / 9.0f), d = z - zw;
        if (z > rise) continue;
        if (d < 0.0f) d = -d;
        if (d < 0.2f && m[0] > 0.0f) scr.wave = 1;
        cv_rect(0, ROOM_HZ + (int32_t)((float)H * z * z), 240, 1, d < 0.09f ? C_HI : d < 0.2f ? C_AMB : C_DIM);
    }
    cv_rect(0, ROOM_HZ, 240, 1, C_GRAY);
    if (m[5] > 0.02f) cv_rect(0, 129 - (int32_t)(100.0f * m[5]), 240, 1, C_GRAY);   /* the lift */
    scr.floor_on = 1;
    scr.sunbig = r > 14; scr.skyon = m[1] > 0.02f; scr.sparkon = m[2] > 0.02f; scr.domeon = m[3] > 0.02f;
    scr.beamon = m[4] > 0.02f; scr.lifton = m[5] > 0.02f;
    cv_blit(0, at_y);
}

static void draw_live(uint32_t now)
{
    static const char *const NAME[6] = {"KICK", "BASS", "TOPS", "PAD", "PLUCK", "LIFT"};
    float m[6], dt = scr.drawn_at ? (float)(now - scr.drawn_at) * 0.001f : 0.0f;
    int i, active = 0;
    for (i = 0; i < 6; i++) { m[i] = floor_meter(&engine, i); if (m[i] > 0.0f) active = 1; }
    if (dt > 0.2f) dt = 0.2f;
    if (active) { scr.phase += dt * engine.bpm * (1.0f / 60.0f); scr.phase -= (float)(int32_t)scr.phase; }
    scr.drawn_at = now ? now : 1u;
    scr.active = (uint8_t)active;
    room_draw(m, floor_kick_age(&engine), 1.0f, 34);
    cv_begin(240, 40, C_BLACK);
    if (panel_at && now - panel_at < 4000u) {    /* the panel touched: the part's six knobs, laid out as they are */
        for (i = 0; i < 6; i++) {
            int32_t x = 6 + (i % 3) * 78, y = 4 + (i / 3) * 18;
            float fr = knob_frac((uint32_t)i);
            cv_text(x, y, &FONT_XS, set.part == 2u && i == 0 ? DRUM_NAME[engine.ts.sel] : KNOB[set.part][i].name, C_WHITE);
            if (set.part == 2u && i == 0) continue;
            cv_rect(x + 46, y + 3, 26, 5, C_LINE);
            cv_rect(x + 46, y + 3, (int32_t)(26.0f * (fr < 0.0f ? 0.0f : fr > 1.0f ? 1.0f : fr)), 5, C_HI);
        }
        cv_blit(0, 196);
        return;
    }
    for (i = 0; i < 6; i++) {                /* a meter a part; the one on the panel marked */
        int32_t x = 6 + (i % 3) * 78, y = 4 + (i / 3) * 18;
        if ((uint32_t)i == set.part) cv_rect(x - 4, y + 3, 2, 7, C_AMB);
        cv_text(x, y, &FONT_XS, NAME[i], m[i] > 0.02f ? C_WHITE : C_GRAY);
        cv_rect(x + 40, y + 3, 30, 5, C_LINE);
        cv_rect(x + 40, y + 3, (int32_t)(30.0f * m[i]), 5, C_AMB);
    }
    cv_blit(0, 196);
}

/* ------------------------------------------------------------ the boot screen --- */
static int intro_on, splash_named;
static uint32_t intro_t0, intro_midi;
static void splash_name(void)
{
    int32_t x, y;
    splash_named++;
    cv_begin(240, 48, C_BLACK);              /* the name, three times the header's size (drawn small, then enlarged in place) */
    cv_text((80 - text_w(&FONT_B, APP_NAME)) / 2, 0, &FONT_B, APP_NAME, C_WHITE);
    for (y = 47; y >= 0; y--)
        for (x = 239; x >= 0; x--)
            cv_px[y * 240 + x] = cv_px[(y / 3) * 240 + x / 3];
    cv_blit(0, 30);
}
static void splash_room(float rise)
{
    static const float none[6];
    room_draw(none, 100.0f, rise, 94);
}
void app_splash(void)                        /* night: the name over the horizon, the sun not yet up */
{
    lcd_fill(0, 0, 240, 240, C_BLACK);
    splash_name();
    scr.floor_on = 0;
    splash_room(0.0f);
    intro_on = 1;
    intro_t0 = 0;
    intro_midi = midi_count;
}
/* It moves (app_frame): over 1.4 s the sun comes up and the floor's lines run out toward us; then it stands a moment.
 * A key, a knob, a button or anything over MIDI ends it at once. 1: it drew this frame */
static int intro_frame(uint32_t now)
{
    static uint32_t last;
    int k, touched = ui.keys || ui.btn || midi_count != intro_midi;
    if (!intro_on) return 0;
    if (!intro_t0) { intro_t0 = now ? now : 1u; splash_name(); }
    for (k = 0; k < (int)NE; k++) if (ui.turned_at[k] >= intro_t0) touched = 1;
    if (touched || now - intro_t0 >= 2000u) {
        intro_on = 0;
        lcd_fill(0, 0, 240, 240, C_BLACK);
        scr.drawn_at = 0;
        ui.redraw = 1;
        return 0;
    }
    if (now - last >= 60u) {
        float p = (float)(now - intro_t0) * (1.0f / 1400.0f);
        last = now;
        p = p > 1.0f ? 1.0f : p;
        splash_room(p * p * (3.0f - 2.0f * p));
    }
    return 1;
}

void app_ui_init(void)
{
    touch_on(1);                             /* velocity and pressure: the keys' readings on */
    lcd_fill(0, 0, 240, 240, C_BLACK);
    ui.redraw = 1;
}

void app_frame(void)
{
    static uint32_t last_pct, lit_until, last_ble, last_midi;
    uint32_t i, now = plat_ms(), pct = plat_master() * 100u / 4096u;
    input();
    speak();
    if (stats_req) {                         /* F0 7D 46 4C, CPU %, overruns, cores, the bass's note, F7 */
        uint8_t f[9] = {0xF0, 0x7D, 0x46, 0x4C, 0, 0, 0, 0, 0xF7};
        stats_req = 0;
        f[4] = (uint8_t)(plat_cpu_pct() > 127u ? 127u : plat_cpu_pct());
        f[5] = (uint8_t)(plat_xruns() & 0x7Fu);
        f[6] = (uint8_t)(1 + (plat_cpu2_on() != 0));
        f[7] = (uint8_t)(bass_note(&engine.bass) & 0x7F);
        plat_sysex_send(f, sizeof f);
    }
    if (intro_frame(now))
        return;
    if (now - scr.drawn_at >= 66u || !scr.drawn_at) {      /* the room: while anything sounds, and once more as it stops */
        int a = 0, k;
        for (k = 0; k < 6; k++) if (floor_meter(&engine, k) > 0.0f) a = 1;
        if (a || scr.active || !scr.drawn_at || (panel_at && now - panel_at < 4200u)) draw_live(now);
    }
    for (i = 0; i < NE; i++)                 /* an encoder's light goes out */
        if (ui.turned_at[i] && now - ui.turned_at[i] < 400u && now > lit_until)
            lit_until = ui.turned_at[i] + 300u;
    if (lit_until && now >= lit_until) {
        lit_until = 0;
        ui.redraw = 1;
    }
    if (FM1B_BLE_CENTRAL) {                  /* looking: a device found is named at once (REC connects to it) */
        static int found;
        int n = ui.looking ? btdev_count() : 0, ev;
        btdev_page(ui.looking && !set.ble_off);
        if (n > found && btdev_pick() < n)
            ble_device_say();
        found = n;
        while ((ev = btdev_event()) != BTDEV_NONE)   /* a device connected, given up or lost */
            if (ev == BTDEV_CONNECTED || ev == BTDEV_NO_ANSWER || ev == BTDEV_LOST)
                app_say("DEVICE", btdev_word(ev));
    }
    if (midi_count != last_midi) {
        last_midi = midi_count;
        ui.redraw = 1;
    }
    if (pct != last_pct || (uint32_t)(plat_ble_connected() | plat_ble_device() << 1) != last_ble ||
        (ui.msg_until && now >= ui.msg_until)) {
        last_pct = pct;
        last_ble = (uint32_t)(plat_ble_connected() | plat_ble_device() << 1);
        if (now >= ui.msg_until)
            ui.msg_until = 0;
        ui.redraw = 1;
    }
    if (ui.redraw) {
        ui.redraw = 0;
        draw();
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "octave"))
        *got = set.octave;
    else if (!strcmp(what, "wave"))
        *got = set.part;
    else if (!strcmp(what, "note"))
        *got = voice_note >= 0 ? voice_note : bass_note(&engine.bass);   /* a key held here, or the bass's note from MIDI */
    else if (!strcmp(what, "kicks")) *got = (int)kicks;
    else if (!strcmp(what, "part")) *got = set.part;
    else if (!strcmp(what, "topsel")) *got = engine.ts.sel;
    else if (!strncmp(what, "kv", 2) && what[2] >= '0' && what[2] <= '5' && !what[3]) *got = knob_get((uint32_t)(what[2] - '0'));
    else if (!strcmp(what, "bpm")) *got = (int)(engine.bpm + 0.5f);
    else if (!strcmp(what, "intro")) *got = intro_on;
    else if (!strcmp(what, "introname")) *got = splash_named >= 2;
    else if (!strcmp(what, "splashfloor")) *got = scr.floor_on;
    else if (!strcmp(what, "sunbig")) *got = scr.sunbig;
    else if (!strcmp(what, "kickwave")) *got = scr.wave;
    else if (!strcmp(what, "skyon")) *got = scr.skyon;
    else if (!strcmp(what, "sparkon")) *got = scr.sparkon;
    else if (!strcmp(what, "domeon")) *got = scr.domeon;
    else if (!strcmp(what, "beamon")) *got = scr.beamon;
    else if (!strcmp(what, "lifton")) *got = scr.lifton;
    else if (!strcmp(what, "bassnote")) *got = bass_note(&engine.bass);
    else if (!strcmp(what, "kicktune")) *got = (int)engine.ks.tune;
    else if (!strcmp(what, "dirty"))
        *got = set_dirty || kit_dirty;
    else if (!strcmp(what, "vel"))           /* the last key's velocity and pressure */
        *got = ui.vel[ui.last_key];
    else if (!strcmp(what, "prs"))
        *got = ui.prs[ui.last_key];
    else if (!strncmp(what, "turns", 5))    /* turnsN: encoder N's count (plat.h EN_*) */
        *got = ui.turns[atoi(what + 5) % NE];
    else
        return 0;
    return 1;
}
#endif
