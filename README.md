# UFO BOX

**A drum-machine firmware for the M-VAVE FM-1.**
Pick a style, set how busy and how hard it plays, and it plays a real, believable beat that loops. Jam over it on guitar or synth.

Free and open source (GPL-3.0). A fork of [Sloop](https://github.com/isod89/sloop-fm1), which is built on [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita / Hügelton Instruments.

[Release notes](RELEASE-NOTES-V1.md) · [Start here](UFO-BOX-START-HERE.md) · [Drummer manual](FM1-DRUMMER-MANUAL.md) · [Build and flash](UFO-BOX-CHECKLIST.md) · [Sloop's own README](SLOOP-README.md)

## What it does
- A drummer with ten styles (rock, blues, funk, pop, reggae, hip-hop, half-time, break, jungle, lo-fi punk), complexity, intensity, fills, swing, ghost notes, humanize and more.
- Two drum tracks: a main kit and a percussion section.
- Kick-and-snare feels: half, normal, 3:2, double, quarter, 4 floor, backbeat, shuffle, half-time shuffle, push and drag.
- Sloop's punch-in FX, several at once, recorded and looped, with undo and redo.
- A compressor send, twelve visualizers and a UFO game that plays itself until you turn the knob.
- The FM-1 stays the tempo master: Start, Stop and MIDI clock over USB-C.

## Install
Open the [installer page](https://barfwave.github.io/ufo-box/webapp/installer/) in Chrome or Edge, with the FM-1 plugged straight into the PC, and flash. The firmware file `UFO-BOX-V1.fwsc` is also on the [Releases](../../releases) page. See the release notes for the steps and for the known limits.

## Build it yourself
See [BUILDING.md](BUILDING.md) and [UFO-BOX-CHECKLIST.md](UFO-BOX-CHECKLIST.md). You need the JieLi compiler and three files of the AC79 SDK.

## Status
V1, the first build release. A beta: install at your own risk, and please [report](../../issues) what you find.

## Licence
GPL-3.0, see [LICENSE](LICENSE) and [LICENSING.md](LICENSING.md). M-VAVE and FM-1 are trademarks of their owners; this project is not made or endorsed by M-VAVE.
