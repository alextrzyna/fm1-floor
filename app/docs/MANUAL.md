# FLOOR

FLOOR is everything in a dance track except the lead, for the M-VAVE FM-1: a kick, a bass, drums, a pad, a pluck
and risers, with a reverb, a tempo echo and the pump that ducks everything under the kick. It has no sequencer.
Something else plays it over MIDI (a sequencer, a computer, a groovebox), a part a channel, and every control
answers a MIDI controller. Its own keys and knobs are for shaping the sounds and trying them.

![FLOOR's screen while a track plays: a dance floor running to the horizon, the kick as a sun, the bass as a skyline, sparks, a dome and two beams](img/screen-playing.png "FLOOR playing")

FLOOR has a companion, ANTHEM, a supersaw lead. Two FM-1s, one with each, make a whole track; one FM-1 can hold
either in turn.

---

## Contents

1. Install
2. The six parts
3. The screen
4. The panel
5. Saving
6. The pump, the reverb and the echo
7. MIDI
8. Other firmwares on the same FM-1
9. Troubleshooting

---

## 1. Install

Open the Install page in Chrome or Edge with the FM-1 connected by USB, and follow it. You install at your own
risk; the installer can put M-VAVE's own firmware back. To try FLOOR first, the emulator runs the same code in
your browser, with sound.

FLOOR uses USB and the TRS MIDI input. It has no Bluetooth.

## 2. The six parts

| Part | MIDI channel | What it is |
|---|---|---|
| **KICK** | 10, notes 36 and 35 | A tuned kick with a pitch punch, a click and a driven tail. Note 35 is a softer one. |
| **BASS** | 1 | One note at a time: a saw and a square through a driven filter, over a sub. Made to roll in sixteenths between the kicks. |
| **TOPS** | 10 | Closed hat (42, 44), open hat (46), clap (39), snare (38, 40), ride (51), crash (49) and shaker (70). The closed hat stops the open one. |
| **PAD** | 2 | Six notes of three detuned saws each, wide, with a slow filter. |
| **PLUCK** | 3 | Six notes of the same kind, short, with a filter that snaps shut. |
| **LIFT** | 4 | Risers and falls, a note a gesture: noise riser (60), tone riser (62), fall (64), impact (65), reverse swell (67). Hold the note for as long as the gesture should run; its length is counted in beats. |

## 3. The screen

![FLOOR at rest: the floor's grid and nothing lit](img/screen-ready.png "FLOOR at rest")

The screen is a room, and each part lights one thing in it. Nothing sounding, nothing lit.

- **The sun** on the horizon is the kick: it swells with each hit, and a line runs down the floor from it.
- **The skyline** is the bass.
- **Sparks** in the sky are the tops.
- **The dome** is the pad, and **the two beams** are the pluck.
- **A line climbing the picture** is the lift.

Under the room are the tempo, the last MIDI message that came in, and the volume. At the bottom are six meters, a
part each, with a mark beside the part the panel is on. When you choose a part or turn a knob, the meters give way
for a few seconds to that part's six controls.

## 4. The panel

Six buttons choose a part. Its button stays lit, its name shows beside FLOOR at the top, the six knobs become its
controls, and the keys play it. The PRESET knob steps through the parts too.

| Button | Part | K1 | K2 | K3 | K4 | SELECT | ALGO | The keys |
|---|---|---|---|---|---|---|---|---|
| HOME | KICK | Tune | Punch | Click | Drive | Tail | Level | Every key is the kick |
| ENV | BASS | Cutoff | Resonance | Filter envelope | Decay | Square mix | Level | Notes, from F1 |
| LFO | TOPS | Which drum | Tune | Decay | Level | Pan | All the tops | A drum a key: hat, open hat, clap, snare, ride, crash, shaker, and round again |
| FX | PAD | Cutoff | Attack | Release | Detune | Reverb | Level | Notes, from F3 |
| ARP | PLUCK | Cutoff | Decay | Filter envelope | Resonance | Echo | Level | Notes, from F3 |
| EDIT | LIFT | Length in beats | Tone riser's first note | Reverb | Echo | Pump | Level | A gesture a key: noise riser, tone riser, fall, impact, reverse swell, and round again |

![The TOPS part chosen: the open hat's tune, decay, level and pan, and the level of all the tops](img/panel-tops.png "The panel on the tops")

- On **TOPS**, four of the knobs belong to one drum at a time. Play a drum's key, or turn K1, to choose which.
- **OCT-** and **OCT+** move the keys of the bass, the pad and the pluck an octave, two each way.
- What you play on the keys goes out over USB as notes on the part's channel.

The knobs are the controls you reach for most. Every part has more, all of them MIDI controllers (section 7).

## 5. Saving

**SAVE** lights when a knob has changed something. Press it and the whole kit is kept: every control of every
part as it is now, whether you set it from the panel or over MIDI, with the octave and the part you are on. FLOOR
starts with that kit from then on.

There is one kit. A sequencer that sends its own controllers at the start of a song gets the sound it asks for
whatever is saved.

## 6. The pump, the reverb and the echo

- **The pump:** each kick ducks the bass, the pad, the pluck and the lift, and lets them back. Each part has its
  own depth (controller 85 on its channel), and controller 86 on channel 10 sets how long the way back takes.
- **The reverb and the echo** are shared. Each part sends to them with controllers 91 (reverb) and 94 (echo) on its
  own channel; on channel 10 those two set the tops' sends. Controllers 88, 89 and 90 on channel 10 set the
  reverb's size, the echo's repeats and the echo's time in sixteenths (1 to 8).
- **Tempo:** the echo and the lift count from it. A MIDI clock coming in sets it; without one, controller 87 on
  channel 10 does (60 plus the value, in beats a minute).

The low end is kept in the middle of the two speakers, and a limiter at the end keeps the whole mix from clipping.

## 7. MIDI

FLOOR listens over USB and the TRS input. Controllers are 0 to 127.

**Channel 10: the kick, the tops and what is shared**

| Controller | Control |
|---|---|
| 20 | Kick tune (24 to 48: the note its tail sits on) |
| 21, 22, 23, 24 | Kick punch, click, drive, tail |
| 7 | Kick level |
| 11 | Level of all the tops |
| 12 | Which drum the next four are for: send the drum's note number |
| 13, 14, 15, 16 | That drum's tune, decay, level, pan |
| 86 | Pump time |
| 87 | Tempo (60 plus the value) |
| 88, 89, 90 | Reverb size, echo repeats, echo time in sixteenths |
| 91, 94 | The tops' reverb and echo sends |

**Channel 1: the bass**

| Controller | Control |
|---|---|
| 74, 71 | Cutoff, resonance |
| 24, 75 | Filter envelope, decay |
| 23 | Drive |
| 25 | Sub |
| 26 | Square mix (saw at 0, square at 127) |
| 5 | Glide |
| 72 | Release |
| 7 | Level |
| 85 | Pump depth |
| 91, 94 | Reverb and echo sends |

**Channels 2 and 3: the pad and the pluck**

| Controller | Control |
|---|---|
| 73, 75, 70, 72 | Attack, decay, sustain, release |
| 74, 71 | Cutoff, resonance |
| 24, 25 | Filter envelope, filter decay |
| 26, 27 | Detune, width |
| 28 | How far the filter follows the keys |
| 7 | Level |
| 85 | Pump depth |
| 91, 94 | Reverb and echo sends |

**Channel 4: the lift**

| Controller | Control |
|---|---|
| 20 | Length in beats |
| 21 | The tone riser's first note |
| 7 | Level |
| 85 | Pump depth |
| 91, 94 | Reverb and echo sends |

Controllers 120 and 123 stop a channel's notes.

## 8. Other firmwares on the same FM-1

FLOOR, ANTHEM and BLOOM can take turns on one FM-1 and each keeps what you saved in it. FLOOR and ANTHEM share one small saved block in a part of the FM-1's memory that BLOOM never uses, and each changes only its own half of it.

Installing one of those and coming back does not lose your kit.

M-VAVE's own firmware is different. Putting it back on the FM-1 and then returning clears what was saved: your kit
here, and what BLOOM saved too. If you go back to M-VAVE's firmware, expect to start again afterwards.

## 9. Troubleshooting

- **No sound from the keys:** check which part the panel is on (its button is lit), and MASTER.
- **The echo is out of time:** send FLOOR your sequencer's MIDI clock, or set controller 87.
- **Crackles when everything plays at once:** FLOOR uses both of the FM-1's processor cores, and a full track runs
  them at about nine tenths of what they can do. If one core stops it carries on with one, and a full track is
  then too much: turn the FM-1 off and on.
