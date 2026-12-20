# UFO BOX V1: start here

UFO BOX is Sloop turned into a drum machine for the M-VAVE FM-1: two drum tracks (MAIN KIT and PERCUSSION), a built-in drummer, the Sloop FX, a compressor send in place of the chorus, a drum visualizer and the Barfware splash.

**Nothing here has run on a real FM-1.** It passed about 40 host tests (gcc, on a PC), but the real compile (JieLi clang) and the flash happen on your PC. If the build prints an error, send it back and it gets fixed.

## Build and flash (Windows)
Same as Sloop (see BUILDING.md, "Windows (WSL)"): run `INSTALL-SLOOP.bat`. It builds in WSL (JieLi toolchain + the three SDK files in `build/deps/ac79`) and opens the installer. The package is named `barfbeat-<release>.fwsc`.

## Controls (all adjustable later)
- **TRACKS screen, KNOB 1**: flips between the two drum tracks (high = MAIN KIT, low = PERCUSSION). It starts on the main kit.
- **ARP tap on a drum track**: the drummer's knob banks (seven; each tap steps to the next, after the last it wraps). HOME goes back to TRACKS. **ARP hold** is still the roll. There is no ARP page on the drum tracks.
- **Banks (4 knobs each)**
  1. STYLE, CMPLX, INTENS, FEEL (half / normal / 3:2 / double)
  2. KICK, SNARE, HATS, TOMS on/off
  3. CYMB, PERC on/off, K+S (kick-and-snare: half / normal / 3:2 / double / quarter / 4 floor / backbeat / shuffle / half-time shuffle / push / drag), VARI (A/B)
  4. SWING, FILLS (off / every 4 or 8 bars, small or big), GHOST, HAT (normal / closed / open)
  5. HUMAN, PUSH (percussion ahead / behind), GRIT (bit-crush and drive on both drum tracks)
  6. KIT, PKIT, LEVEL, PLEVEL (main kit, percussion kit, their levels)
  7. PSTYLE (SAME or any style), PCMPLX, PINTENS (the percussion track's own)
- **Styles**: ROCK, BLUES, FUNK, POP, REGGAE, HIPHOP, HALF, BREAK, JUNGLE, LOFI PUNK.
- **FILL key** (the same key as in Sloop's MIX layer): fill now / next bar.
- **FX**: the same pages as Sloop; CMP (compressor send) replaces the chorus; each drum track has its own sends.
- **Punch-in FX (hold FX + key)**: several at once. A ring effect (loops, stutter, reverse, stop, half, echo, wobble, rewind, oct up, flanger, freeze) can be held with filters, phone, crush, alias, gate, kills, auto-pan, mono or fade out. Two ring effects: the newest wins. Let go of the newest and the older one comes back.
- **FX recording**: REC on and playing, hold FX keys: it is recorded and replayed every pass (your live hold wins over the replay). **FX + OCT-** undo, **FX + OCT+** redo (at the next bar line), **FX + both OCT** clear all. Eight takes kept.
- **UFO game**: it flies itself when it opens (an autopilot that dodges and shoots). Turn KNOB 1 and you take over; crash and don't turn the knob and the autopilot flies again.
- **Visualizer**: as in Sloop, with a DRUM KIT style and the Barfware logo behind.

## Not done yet
- The drummer settings (style, banks, GRIT, percussion style) are not saved in a project; they reset when you power off.
- The CMX per-channel blend knob (each drum track already has its own CMP send), the tambourine lane, the pixel icons.
- Real tom and ride patterns per style, and the big-fill timing, still need tuning by ear.
- Amp side: the MIDI clock-follow patch for Barfware is a separate job.
- The golden test hashes were not regenerated (needs the toolchain).

## If something is off
Tell me what you see (the build error text, or what the screen/sound does). The source is a zip of the whole tree.
