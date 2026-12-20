# UFO BOX V1: the first build release

A drum-machine firmware for the M-VAVE FM-1. You pick a style, set how busy and how hard it plays, and it plays a real, believable beat that loops, so you can jam over it on guitar or synth. It is a fork of [Sloop](https://github.com/isod89/sloop-fm1), which is built on [Felucca](https://github.com/hugelton/Felucca). GPL-3.0.

## What is in it

**The drummer**
- Ten styles: ROCK, BLUES, FUNK, POP, REGGAE, HIPHOP, HALF, BREAK, JUNGLE and LOFI PUNK.
- COMPLEXITY adds parts as it rises; INTENSITY plays softer or harder.
- FEEL for the whole beat: half time, normal, 3:2, double time. Tempo and MIDI clock never change.
- K+S for the kick and snare alone, eleven choices: half, normal, 3:2, double, quarter, 4 floor, backbeat, shuffle, half-time shuffle, push and drag.
- Parts on and off: kick, snare, hats, toms, cymbals, percussion.
- Small and big fills on their own intervals, variation A or B, swing, ghost notes, hat mode, humanize, push, and GRIT (crush and drive).
- Changes land on the next bar.

**Two drum tracks**
- BEAT (the main kit) and PERCUSSION (shakers, tambourine, claps, congas, cowbell), each with its own style, kit, level, FX and compressor send.

**FX**
- Sloop's punch-in FX, now several at once: loops, stutter, reverse, stop, half, echo, wobble, rewind, flanger, freeze and more.
- Record the punch-ins and the filter sweep while REC plays; they loop back. Undo and redo snap to the bar.
- A compressor send replaces the chorus.

**Look and feel**
- The home-screen UFO is the logo: the startup screen, the installer, the manual.
- Four knob colours (blue, green, yellow, purple) on every settings page, and a colourful step grid with a colour per family of sounds.
- Twelve visualizers. The first is a side-scrolling UFO game that flies itself until you turn KNOB 1; crash and don't touch the knob and the autopilot is back.

**Tempo master**
- The FM-1 sends Start, Stop and MIDI clock over USB-C, so an amp or synth on the same hub follows it.

## Install

1. Open the installer page: https://barfwave.github.io/ufo-box/webapp/installer/ (Chrome or Edge). Press Ctrl+Shift+R on the page first.
2. Plug the FM-1 straight into the PC (not through a hub) and flash.
3. To go back to the stock firmware, use M-UPGRADE as for Sloop.

The firmware file `UFO-BOX-V1.fwsc` is also in the assets below.

The build instructions are in `BUILDING.md` and `UFO-BOX-CHECKLIST.md` if you want to build it yourself.

## Known limits
- Drummer settings are not saved in a project yet; they reset at power off.
- No separate compressor blend knob per channel yet (each drum track has its own CMP send).
- Tom and ride patterns per style and the big-fill timing still need tuning by ear.
- A small glitch can show in the top row when you switch between percussion and beat on the style screen with effects loaded. It is not yet understood.
- Still a beta: install at your own risk, and please report what you find.

## Credits
Sloop by isod89, Felucca by Leo Kuroshita / Hügelton Instruments. Samples under CC0, see `assets/samples-cc0/CREDITS.txt`. M-VAVE and FM-1 are trademarks of their owners; this project is not made or endorsed by M-VAVE.
