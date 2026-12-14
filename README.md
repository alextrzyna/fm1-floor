# FLOOR

**The rest of the track, for the M-VAVE FM-1: kick, bass, drums, pad, pluck and risers.**

FLOOR is a sound module for dance music. It has no sequencer and no lead: something else plays it over MIDI, a
part a channel, and it turns that into a kick with a rolling bass under it, hats and claps, a wide pad, a pluck,
risers and falls, a reverb, a tempo echo, and the pump that ducks everything under the kick. It uses both of the
FM-1's processor cores.

[![License: MPL-2.0](https://img.shields.io/badge/license-MPL--2.0-blue.svg)](LICENSE)

![FLOOR's screen while a track plays: a dance floor to the horizon, the kick as a sun, the bass as a skyline](docs/img/screen.png)

[Watch the teaser on YouTube](https://www.youtube.com/watch?v=cxl9iOLZhI8): ANTHEM and FLOOR playing one track together, with both screens moving to the music.

## What it is

- **Six parts:** KICK and TOPS on channel 10, BASS on 1, PAD on 2, PLUCK on 3, LIFT on 4.
- **Seven drums** beside the kick: closed and open hat, clap, snare, ride, crash and shaker.
- **Six-note pad and pluck**, three detuned saws a note.
- **Five gestures** in the lift: noise riser, tone riser, fall, impact and reverse swell, counted in beats.
- **The pump:** every part ducks under the kick by its own amount.
- **A reverb and a tempo echo**, with a send for every part. It follows MIDI clock.
- **Every control is a MIDI controller.** The panel reaches the main ones: a button a part, six knobs each, and
  the keys play the part you are on. SAVE keeps the kit.
- **A screen that shows the track:** a room where each part lights one thing.
- **It shares the FM-1 politely.** FLOOR, its companion ANTHEM, and BLOOM each keep what you saved when you swap
  between them.

ANTHEM is the other half: a supersaw lead with a whole FM-1 behind it.

## Install

See the [manual](app/docs/MANUAL.md). You install at your own risk; the installer can put M-VAVE's own firmware
back.

## Build

```
git clone --recursive https://github.com/alextrzyna/fm1-floor
sh base/tools/setup_toolchain.sh
sh build.sh            # app/build/floor.fwsc
sh build.sh --host     # the simulator
sh app/tests/run_tests.sh
```

## Credits

By Alex Trzyna. Built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal and felucca-bsp,
from Felucca by Leo Kuroshita, Hügelton Instruments. MPL-2.0.

M-VAVE and FM-1 are trademarks of their owners. FLOOR is not affiliated with M-VAVE.
