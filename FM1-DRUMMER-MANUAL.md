# FM-1 Drummer, user manual (draft for V1)

A drum machine for the M-VAVE FM-1, built on Sloop and made to sit next to your Barfware amp. You pick a style, set how busy and how hard it plays, and it gives you a real, believable beat that loops. You jam over it on guitar or synth.

**Build status (read this first).** The beat brain, the compressor and the Barfware start-up and visualizer logo are written and tested. The key and knob wiring, the two-drum-track rework and stacking several held FX are not finished yet. So the sections below say what each control does. The exact key names get filled in once the wiring is done.

---

## 1. The idea

You don't program steps. You choose:

1. **Style**, which is the kind of groove.
2. **Complexity**, how many parts play.
3. **Intensity**, how hard it hits.
4. **Feel**, half time, normal, 3:2 or double time.
5. **Fills**, which break the loop up.

Every style is a **hand-written groove**, not random notes. The grooves are written by hand and play the same way every time. Variation only ever changes things that a real drummer would change.

## 2. The styles (the presets)

| Style | What it is | Good for |
|---|---|---|
| **ROCK** | Kick on 1, snare on 2 and 4, straight eighth hats | Almost anything. The default. |
| **BLUES** | Swung shuffle on an eighth-note grid (66% swing) | Slow blues, 12-bar jams, soulful guitar |
| **FUNK** | Syncopated kick, ghost-note snares, 55% swing | Tight rhythm guitar, clavinet-style synth |
| **POP** | Four on the floor, off-beat open hats, claps on 2 and 4 | Dance and pop loops, synth arps |
| **REGGAE** | One drop: kick and rim on beat 3, shaker, cowbell and conga touches | Skank guitar, dub |
| **HIPHOP** | Boom bap, swung sixteenths (58%) | Sampled-style loops, slow synth lines |
| **HALF** | Half-time: snare on beat 3, space between hits | Heavy riffs, ballads, doom or sludge |

Every style is 2 bars long and lines up with the bar, so loops repeat cleanly.

## 3. Complexity (how busy)

Complexity runs 0 to 15 and works in four tiers. It only ever **adds** parts and never changes the core groove.

- **Tier 1 (0–3):** the backbone only, kick, snare and hat.
- **Tier 2 (4–7):** adds ghost notes, an open hat and a second kick.
- **Tier 3 (8–11):** adds 16th hats, ghost snares and extra kicks.
- **Tier 4 (12–15):** adds the crash on the 1, rim clicks and little tom touches.

At the top tier some ghost notes drop out here and there, so a long loop doesn't sound robotic. The kick and snare backbeat is never moved.

## 4. Intensity (how hard)

Intensity runs 0 to 15 and only changes **how hard** the notes hit, never where they are.

- **Low (0–4):** soft, close to brushes or a quiet room. Accents are gentler.
- **Middle:** normal playing.
- **High:** accented hits come out hard, with ghost notes still light underneath.

## 5. Parts

Switch parts on or off to thin the kit out: kick, snare, hats, cymbals, toms and percussion. Mute the hats to leave just the heart of the beat. Mute the kick and snare to leave only the percussion.

## 6. Feel: half, normal, 3:2, double

Press the feel key to step **half time → normal → 3:2 → double time**, then it wraps around.

- **Half time:** the pattern runs at half speed.
- **Normal:** as written.
- **3:2:** the pattern runs one and a half times as fast, a dotted, rolling push.
- **Double time:** twice as fast.

The tempo and the MIDI clock to the amp **don't change**. The drums change feel but the beat stays put, so your amp loop stays in sync. A change waits for the next bar line, so it lands cleanly.

## 7. Fills

- **Fill key:** a one-shot fill at the end of the current bar. A small fill takes the last beat and a big fill takes the last half bar.
- **Auto-fill:** an optional fill every 4 or 8 bars, with an **amount** setting for how big.
- Fills only touch the end of the bar. The groove before them keeps going, and a crash can open the next bar.

## 8. Variation

The variation key swaps in the next tier of detail for a bar or two, like a drummer who changes it up. Seed-based, so it's repeatable. It never moves the kick or snare backbeat.

## 9. Playing and stopping

- **Play** starts the pattern from **bar 1**, every time.
- **Stop** stops it.
- The FM-1 is the **tempo master**. It sends Start, Stop and MIDI clock over USB-C to the amp.

## 10. Linking to the Barfware amp

1. Connect the FM-1 and the Pocket AMP by USB-C.
2. On the amp, turn on its clock setting. The amp then follows the FM-1's tempo and waits for the next bar before recording.
3. Press Play on the FM-1. The amp's loop recording lines up with bar 1.

This needs the next Barfware patch on the amp, which is planned but not built yet (clock follow, plus bar-snapped record when the clock setting is on).

## 11. Two drum tracks

There are **2 drum tracks**, with no keyboards or synth parts. Run a main beat on one and layer percussion or a second kit on the other.

## 12. FX (from Sloop)

- **Hold-FX screen.** Hold an FX key and it's on while held, off when you let go. It works as it does on Sloop, and you can **hold several effects at once**, for example the phaser plus a loop.
- **Arp / roll and ratchets** are kept as on Sloop.
- **FX fader page.** It now works on the drums too: DIST, **CMP**, DLY and REV.

## 13. Compression (always on)

The chorus is replaced by a **compressor**. It's on all the time and sits on the effects page, where the chorus fader was.

- **CMP**, how much of each track goes into the compressor.
- **THR**, the threshold. Lower means more of the sound gets squeezed.
- **RAT**, the ratio, how hard it squeezes.

Start with the defaults. Turn **CMP** up for a tighter, punchier kit.

## 14. Start-up and visualizer

- **Start-up:** the BARFWARE picture, with the name spelling out letter by letter, like on the amp.
- **Visualizer:** reached the same way as in Sloop (HOME on the tracks screen). The BARFWARE logo sits faintly behind every style. SELECT steps through the styles. The last style is **SPLASH**, which is the logo itself pumping with the beat.

## 15. Quick recipes

- **Blues jam:** BLUES, complexity 4, intensity 6, auto-fill every 8 bars.
- **Funk groove:** FUNK, complexity 9, intensity 9, variation on.
- **Dance loop:** POP, complexity 6, intensity 11, feel normal.
- **Heavy and slow:** HALF, complexity 5, intensity 13, big fills.
- **Switch it up mid-song:** go to 3:2 for a bar, then back to normal.

## 16. Compiling and flashing

Firmware has to be built on your Windows PC with the JieLi toolchain and the three AC79 SDK files listed in Sloop's BUILDING.md. This workspace can't reach those downloads.

---

## 17. Drummer options

The drummer's options, in one place.

**Main screen**
- **Presets list:** pick a style. A preset holds all the settings below.
- **Complexity and intensity:** two knobs, how busy and how hard.
- **Kit pieces:** on and off for kick and snare, hi-hat, cymbals, toms and percussion (tambourine, shaker, clap). Each one gets its own **pattern variation slider** that picks a different pattern for that piece.
- **Kick and snare half time / double time:** K+S, a switch on the kick and snare alone: half, normal, 3:2, double, quarter, 4 floor, backbeat, shuffle, half-time shuffle, push and drag. The FEEL switch does the whole beat. This one only changes the kick and snare.
- **Fills knob:** how many fills and how long. It has a **lock**, so switching presets leaves it alone.
- **Swing knob** with an **8th / 16th** switch, and a **lock** too.

**Details page**
- **Feel:** the drummer plays ahead of the beat or behind it (lazy).
- **Ghost notes:** how many soft, off-beat snare and kick hits.
- **Hi-hat:** how open or closed the hat is.
- **Humanize:** loosens the timing so it isn't perfectly quantized.
- **Phrase variation:** how much the pattern changes over several bars.

Feel and humanize need small timing shifts on individual hits. I still have to check that Sloop's step engine can do that. If it can't, they come later.

---
## UFO BOX V1 (current controls)
The control layout in `UFO-BOX-START-HERE.md` replaces earlier key notes in this manual where they differ: two drum tracks (MAIN KIT and PERCUSSION), seven knob banks on ARP tap, FX stacking, FX recording with undo and redo, GRIT. The manual is to be rewritten in full after the first run on the FM-1.
