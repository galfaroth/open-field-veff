# Veff packs for open-field

Effects for the OP-1 Field, as packs for [open-field](https://github.com/LaP0573/open-field) (OS 1.7.3, level 10; veffgraindelay and veffgranular were built for open-field 0.14 and tried on base 37, release 0.19).

- Each effect appears in the unit's own lists of effects: shift and T3 on a sound, and the master's list on the mixer.
- Each effect also appears on every wagon of fx train.
- Each effect declares its wagons (base 44; veffbode 17, veffgraindelay 5, veffrosion 10, veffrrrr 9, veffshaper 11, veffurator 11 and on, veffeq, veffsmear and vefftransient from the start): on a wagon of fx train, Insert or another host it shows its own page with the shifted controls and keeps its own settings for that wagon.
- Every pack paints the same animated Veff page: a picture that moves with the values and the sound, and four columns with sliders.

Not affiliated with Teenage Engineering or Ableton.

Cycles are per block (64 frames, stereo), measured on a unit. The effect limit is 84,000.

| Pack | What it is | Stands on | Cycles | File |
| --- | --- | --- | --- | --- |
| veffbode | A Bode frequency shifter inside a delay's feedback loop. Knobs: shift, phase, feedback, mix. With shift held: delay (note or ms), sideband, tone, smear, cross. Starts as a jet flanger. | `delay` | ~59,000-65,000 average | [`veffbode.pack`](veffbode.pack) |
| veffrosion | A degrader in the spirit of Erosion: a 0.5 ms delay wobbled by a sine or band-passed noise. Knobs: freq, width, amount, mix. With shift held: mode (sine, noise, wide), tone. | `delay` | ~21,000 average | [`veffrosion.pack`](veffrosion.pack) |
| veffshaper | A parametric waveshaper. Knobs: drive, curve, depth, mix. With shift held: lin, damp, period, output. | `punch` | ~27,000-33,000 average | [`veffshaper.pack`](veffshaper.pack) |
| veffurator | A saturator, 2x oversampled. Knobs: drive, type (analog, sine, medium, hard, fold, digital), output, mix. With shift held: color, freq, clip, dc. | `punch` | ~54,000 average | [`veffurator.pack`](veffurator.pack) |
| veffrrrr | A two-stage distortion in serial routing. Knobs: drive, s1, s2, mix. With shift held: four sub-pages (s1, s2, fb, out); shift and a press of the 1st knob steps between them. Mix starts at 15%. | `nitro` | ~61,000-65,000 average; 82,000-86,000 at heavy settings (a cheaper version is in progress) | [`veffrrrr.pack`](veffrrrr.pack) |
| veffgraindelay | A grain delay in the spirit of Grain Delay: grains read from a stereo delay line, each with its own place and pitch. Knobs: pitch, spray, feedback, mix. With shift held: delay (note or ms), freq, random, spread, reverse. Starts as an octave-up shimmer on the eighth note. | `delay` | ~23,000-26,000 average, 34,769 at most in a first session (declared 56,000) | [`veffgraindelay.pack`](veffgraindelay.pack) |
| veffeq | A four-band EQ: a low shelf, two peaks and a high shelf. Knobs: the four gains (-12..+12 dB). With shift held: the four frequencies; shift and a press of the 2nd or 3rd knob steps that peak's width. | `punch` | ~2,300 average, 14,173 at most (declared 40,000) | [`veffeq.pack`](veffeq.pack) |
| veffsmear | A spectral smear, ported from the OP-XY's Spectral Smear: a 128-point short-time process (Hann window, 64-sample hop) that holds and blurs the spectrum. Knobs: smear (spectral memory), spread (neighbour-bin diffusion), tone (a darkening tilt), level (the wet). With shift held: dry. 128 samples of latency. | `punch` | ~10,700-12,600 average, 16,708 at most in the emulator (declared 24,000) | [`veffsmear.pack`](veffsmear.pack) |
| vefftransient | A transient shaper, ported from the OP-XY's Transient. Knobs: attack (-100..+100 %), sustain (-100..+100 %), drive, output (0..200 %). With shift held: response (fast, medium, slow), clip (off, soft, hard). | `punch` | ~10,100-10,300 average, 23,715 at most in the emulator (declared 40,000) | [`vefftransient.pack`](vefftransient.pack) |

Three engines too: **veff op-4**, a four-operator FM synth in the spirit of Operator ([below](#engine-veff-op-4), [`veffop4.pack`](veffop4.pack)), **veffgranular**, a granular sample synth in the synth's list of engines ([below](#engine-veffgranular), [`veffgranular.pack`](veffgranular.pack)), and **veffchop**, a drum engine that chops the drum sampler's sample into the 24 keys ([below](#drum-engine-veffchop), [`veffchop.pack`](veffchop.pack); needs open-field 0.25).

**New: veffdrumrack**, a drum rack in the same `veffchop.pack`: a WAV file of your own on each of the 24 keys, picked by hand or at random by category (kicks, snares, hats, ... and any folder of yours), with dots over the keys as they play ([below](#drum-engine-veffdrumrack); needs base 47 or later).

## Controls

Every effect uses the four knobs: blue, ochre, grey and red, in that order. Holding shift turns the knobs to a second set of values, which the sound keeps when you save it. The page always shows the set you are turning; on the shift set, a pink tag next to the title says so.

The pictures are rendered on a computer from each pack's own drawing code, at typical settings, scaled 2x.

### veffbode

<img src="pictures/veffbode.png" alt="veffbode" width="480">

| | Blue | Ochre | Grey | Red |
| --- | --- | --- | --- | --- |
| Knobs | shift (-2000..+2000 Hz, fine near 0) | phase (0..359°) | feedback (0..90) | mix |
| Shift held | delay (2/1..1/64 of the tempo, then 0..1000 ms) | sideband (down, both, up) | tone (the loop's low-pass) | smear (all-passes in the loop) |

- A press of the 1st knob sets shift to 0, the 2nd sets phase to 0, the 4th resets mix.
- Shift and a press of the 4th knob toggles **cross**: left and right are swapped in the loop.

### veffrosion

<img src="pictures/veffrosion.png" alt="veffrosion" width="480">

| | Blue | Ochre | Grey | Red |
| --- | --- | --- | --- | --- |
| Knobs | freq (30 Hz..18 kHz) | width (the noise's band) | amount (the depth of the wobble) | mix |
| Shift held | mode (sine, noise, wide) | tone (a low-pass on the grit) | | |

- A press of the 1st knob sets freq back to 1 kHz, the 4th sets mix to 0.

### veffshaper

<img src="pictures/veffshaper.png" alt="veffshaper" width="480">

| | Blue | Ochre | Grey | Red |
| --- | --- | --- | --- | --- |
| Knobs | drive (-12..+24 dB) | curve (a saturating cubic) | depth (a sine ripple along the curve) | mix |
| Shift held | lin (the linear part) | damp (flattens near zero) | period (the ripple's cycles) | output (0..-24 dB) |

- A press of a knob resets it: drive to 0 dB, curve and depth to 0, mix to 100.
- With shift, a press resets that value to its start.

### veffurator

<img src="pictures/veffurator.png" alt="veffurator" width="480">

| | Blue | Ochre | Grey | Red |
| --- | --- | --- | --- | --- |
| Knobs | drive (-36..+36 dB) | type (analog, sine, medium, hard, fold, digital) | output (-36..0 dB) | mix |
| Shift held | color (a peak before the shaper, -100..+100) | freq (the colour's 100 Hz..10 kHz) | clip (a soft clip on the output) | dc (the DC filter) |

- A press of the 1st knob sets drive to 0 dB, the 3rd sets output.
- With shift, a press of the 1st, 3rd or 4th knob switches color, clip or dc off and on.

### veffrrrr

<img src="pictures/veffrrrr.png" alt="veffrrrr" width="480">

The signal runs drive and tilt → stage 1 → stage 2 → output, with a feedback loop back to the input. Each stage is a shaper followed by a filter.

| | Blue | Ochre | Grey | Red |
| --- | --- | --- | --- | --- |
| Knobs | drive (0..36 dB) | s1 (stage 1 amount) | s2 (stage 2 amount) | mix (starts at 15%) |

With shift held there are **four pages**. **Shift and a press of the 1st knob steps to the next page**: s1 → s2 → fb → out → s1. The page's name is shown next to the title.

| Page | Blue | Ochre | Grey | Red |
| --- | --- | --- | --- | --- |
| `S1` (stage 1) | shape (sine, diode, fold, rect, crush, noise) | bias (-50..50) | filter (lp, bp, hp, comb) | freq (30 Hz..18 kHz) |
| `S2` (stage 2) | the same for stage 2 | | | |
| `FB` (feedback) | amount (0..100) | time (1/2..1/64 of the tempo, then 1..1000 ms) | lp (the loop's low-pass) | tone (the input's tilt, dark..bright) |
| `OUT` | out (-24..+12 dB) | | | |

- On `S1` and `S2`, shift and a press of the 4th knob steps the filter's resonance (r0..r7).
- A press of a knob without shift puts its value back to the start.
- The feedback only sings while sound comes in. A gate closes it about 0.4 s after the input goes quiet, so it never runs away.

### veffgraindelay

<img src="pictures/veffgraindelay.png" alt="veffgraindelay" width="480">

Tried on one unit (OS 1.7.3, open-field 0.19): it loads, shows in the lists and on a wagon, and its cost was measured over a short session. Its sound across the settings was checked on a computer.

Incoming sound goes into a stereo delay line (2.97 s). Grains read from it: a new grain starts every 1/freq and lasts
two of those, so two always overlap and their smooth windows add up to one. Each grain gets, when it starts, its own
read place (delay back, plus a random part of spray), its own pitch (pitch plus a random part of random), a random
side (spread) and a direction (reverse). The grains' sum is the wet, and goes back into the line through a soft knee,
times feedback.

| | Blue | Ochre | Grey | Red |
| --- | --- | --- | --- | --- |
| Knobs | pitch (-24..+24 semitones: a semitone a detent, or a cent in fine) | spray (0..500 ms) | feedback (0..95) | mix |
| Shift held | delay (2/1..1/64 of the tempo, then 0..1000 ms) | freq (the grain rate, 1..150 Hz) | random (random pitch, up to ±12 semitones) | spread (each grain's random side) |

- Starts at pitch +12, spray 15 ms, feedback 45, mix 35; delay 1/8, freq 14.9 Hz, random 0, spread 40.
- **Pitch, snap and fine** (version 2). The pack moves the pitch itself: in **snap** (the start) one detent of the blue
  knob is one semitone, so every value from -24 to +24 is met on the way and +5, +7 and +12 are exact. Each grain's
  random pitch is rounded to whole semitones too. A press of the 1st knob switches to **fine** (the page shows
  `PITCH FINE` and the pitch to the cent, `+7.03`): one detent is one cent, and the pitch plays as set. Another press
  goes back to snap, which rounds the pitch to the nearest semitone. The mode is kept with the sound. Sounds saved with
  version 1 open in snap, so a pitch between two semitones plays the nearest one. On fx train's wagons the knob moves
  as before (the unit's steps) and the pitch plays in snap.
- A press of the 2nd knob sets spray to 0, the 3rd and 4th put feedback and mix back to the start.
- With shift, a press of the 1st, 2nd or 3rd knob puts delay, freq or random back to the start.
- Shift and a press of the 4th knob toggles **reverse**: every grain is read backward. The page shows `rev`.
- A grain pitched up starts further back, so it never passes the write place: with pitch up the echo comes later than
  the delay. When a long grain at a high pitch would not fit in the line, the grains get shorter (a higher freq).
- The shortest delay is 2.9 ms (0 ms and 1 ms play as 2.9 ms).

### veffeq

<img src="pictures/veffeq.png" alt="veffeq" width="480">

| | Blue | Ochre | Grey | Red |
| --- | --- | --- | --- | --- |
| Knobs | LOW gain (a shelf) | MID1 gain (a peak) | MID2 gain (a peak) | HIGH gain (a shelf) |
| Shift held | LOW freq (20..630 Hz) | MID1 freq (80 Hz..2.5 kHz) | MID2 freq (320 Hz..10 kHz) | HIGH freq (630 Hz..20 kHz) |

- Every gain is -12..+12 dB, 0 dB at the middle. A press of a knob sets that band to 0 dB.
- With shift, a press of the 1st or 4th knob puts the shelf's frequency back; a press of the 2nd or 3rd steps that
  peak's width (Q 0.4, 0.7, 1.0, 2.0, 4.0). The shift page shows the width in the label.
- The page draws the EQ's curve over 20 Hz..20 kHz, pink between 0 dB and the curve, with a ring on each band.
- The sound: four RBJ biquads in series, stereo, in fixed point. The filter loop is Blackfin assembly: the five
  products of a frame go into the two accumulators, about 20 instructions a frame and band. A band at 0 dB is not
  run, and the coefficients are made again only when a band changes. The pack logs its own cost every 4096 blocks.
- `veffeq_dsp.h` builds on a computer too (`OP1F_HOST`): there the coefficients matched float RBJ within 0.05 dB over
  the whole range, and a sine through a +12 dB peak came out at +12.00 dB.

## Engine: veff op-4

<img src="pictures/veffop4.png" alt="veff op-4" width="480">

A four-operator FM synth in the spirit of Operator, in the synth's list of engines as `veffop-4` (shift and T1 on a synth sound). Each of the four operators A-D has its own wave (sine, saw, square and triangle with 3 to 64 harmonics, noise), ratio (coarse, fine) or a fixed frequency, level, feedback, velocity and key scaling, and its own envelope (attack, decay, sustain, release, initial, peak and end levels, loops: none, loop, beat, sync, trigger). Eleven algorithms; a filter (low, high, band pass, notch, 12 or 24 dB) with its own envelope, drive and key tracking; an LFO (seven shapes, free or synced) to the pitch, the filter and the levels of chosen operators; a pitch envelope; tone and time scaling. Twelve sounds come with it: init, e piano, bell, bass, brass, pad, pluck, metal, organ, growl, kick, lead.

**The page.** The engine's page (T1) is several sections, shown as dots at the top right: MAIN, OSC A, ENV A, OSC B, ENV B, OSC C, ENV C, OSC D, ENV D, FILTER, F ENV, LFO and PITCH. T1 steps to the next one. Each section has four values on the knobs and four more with shift held. On MAIN a press of a knob jumps to OSC A, OSC B, FILTER or LFO; on any other section a press goes back to MAIN.

- MAIN draws the algorithm: the operators as boxes (carriers pink, modulators white, lit by their envelopes), the routes with arrows, feedback as a loop, and the carriers' bus to OUT. Every other section shows a small copy of it, with the section's operator in pink.
- MAIN's eight values (algorithm, FM amount, cutoff, resonance; with shift: time, tone, volume, patch) are the unit's own: it keeps them with the sound, and its LFOs move them. The other sections' 96 values are kept with the sound by the pack (`keeps`, level 10).
- Turning the patch value loads one of the twelve sounds into all the values.

**Cost.** One voice is 27,000-35,000 cycles a block on average in the emulator, about 42,000 at the most (declared 40,000; the unit switches an engine off only far past that). Measured with op1emu at `--timing unit`; tried on one unit with base 58 (open-field 0.39).

`veffop4` builds with `OPEN_FIELD=<an open-field checkout> sh veffop4/tests/build_pack.sh`; `gen_tables.py` writes `operator_tables.h` and `make_recipe.py` the recipe and the sounds. `tests/run_tests.sh` builds the core on a computer with the sanitizers and checks pitch, every algorithm, wave, patch, filter, LFO and loop mode.

## Engine: veffgranular

**Drop a lifted cut on the engine's own page** (version 6, OS 1.7.3+0 only). Lift one track on the tape, open the engine's page (T1) and press drop: the pack calls the firmware's own import of the tape clipboard for that slot's sample, and the grains play the cut. The page says `DROPPING`, then `DROPPED`, or `NOTHING LIFTED`, or `DROP REFUSED` and a number (6: more than one track lifted; 7: the unit is busy with the clipboard; 8: a stereo cut longer than a never-used slot holds). Shift and drop is left to the unit. The call is behind a sum of the firmware's own bytes, so on any other firmware the key is left to the unit and nothing is called. It is made on the display thread, not on the firmware's own worker: on the one unit that tried it, it worked on slots that had held a sampler's sample and on slots that never had; it has not been tried on another unit, and it is not what the firmware's authors planned for. What was read, the risks and the log's lines: [`veffgranular/DROP.md`](veffgranular/DROP.md).

<img src="pictures/veffgranular.png" alt="veffgranular" width="480">

A granular sample synth, in the unit's own list of **engines** (shift and T1 on a synth sound), in the spirit of Granulator III. Each key plays grains of one sample, pitched from the note against the sample's root (C4 unless the file says otherwise). Stereo out, six voices, up to four grains a voice (three with a stereo sample). Built for open-field 0.14 (base level 10).

**What was tried on a unit** (one unit, OS 1.7.3, open-field 0.19): version 6 loads, the engine shows in the list and plays the synth sampler's sample of its slot, its page stands in, and drops on the page were made as described above. Version 1's cost of a render was measured with no sample loaded; with a sample, and for version 6, it is not measured yet. A probe pack confirmed where the synth sampler keeps each slot's sample. Version 4, an earlier build of the drop, hung the same unit at start twice; the cause was not found, and versions 5 and 6 bound the work done each frame. The grains' sound across the settings was tested on a computer.

**The way to work is the sampler's**: lift a cut from the tape and drop it in the sampler, record into it, or load a file, then switch the sound to `veffgranular` (shift and T1) and play that same sample as grains. The engine reads the sample the synth sampler holds for the sound's slot, in place. Where that sample lies was read in the firmware on a computer and confirmed by a probe pack on one unit. From version 2 this is the default; a slot with no sample falls back to a file from the pack's folder.

| Mode (press the 1st knob) | What the grains do |
| --- | --- |
| classic | start at the position (moved by scan), each pushed by a random spray |
| loop | follow a play head that loops a short region from the position: free (four grains long) or 1/16, 1/8, 1/4, 1/2, 1 or 2 bars of the tempo (press the 3rd knob) |
| cloud | as classic, but each grain's spacing, size, pitch and pan are random, and the spray is never under a sixteenth of the sample |

| | Blue | Ochre | Grey | Red |
| --- | --- | --- | --- | --- |
| Knobs | position (0..100% of the sample) | size (5 ms..1 s) | density (0.5..5 grains at once) | spray (0..2 s around the position) |
| Shift held (page A) | scan (-2x..+2x: the position travels through the sample, backwards below 0) | shape (-100 a pluck, 0 an even bell, +100 a swell with a sharp end) | tune (-24..+24 semitones) | reverse (0..100%: the chance that a grain plays backward) |
| Shift held, page B | spread (pan and a little detune between grains) | volume | pitch random (each grain up to ±12 semitones off) | level random (each grain quieter by a random part) |

- **Shift and a press of the 1st knob steps between the two shift pages**, A and B. The tag beside the title says `SHIFT A` or `SHIFT B`.
- Presses without shift: 1st the mode, 2nd puts shape back to 0, 3rd the loop's length, 4th the next file (1..8).
- With shift, a press of the 2nd, 3rd or 4th knob puts that page's value back: on A shape 0, tune 0, reverse 0; on B volume 80, pitch random 0, level random 0.
- Shape moves the top of each grain's window: at -100 it stands at 1/32 of the grain (an attack, then a long fall), at +100 at 31/32. A rise or a fall is never shorter than 16 frames, so no setting clicks. The grain's length does not change. The four stepped windows of version 1 are gone.
- The eight values of the knobs and of page A are the unit's own: it keeps them with the sound, and its LFOs can move them (shape and reverse too). Page B's four values, the mode, the loop length and the file number are kept with the sound by the pack (level 7, `veffgranular_set`); the LFOs do not reach those.
- **A sound saved with version 1.** Values 6 and 8 were spread and volume there and are shape and reverse now. A version 1 sound is recognised by its saved record, or, when it has none, by those two values standing exactly at version 1's starts (spread 30, volume 80); its spread and volume are then moved to page B, and shape and reverse start at 0. A version 1 sound whose spread or volume you changed and which has no record (you never pressed a knob on its page) cannot be told apart: it loads with a shape and a reverse made from its old spread and volume, and with spread 30 and volume 80. Set them once and save.
- The page draws the sample's overview, the position and the spray's reach, and every grain that sounds, as a pink stroke as tall as its window is open, moving as it plays; a grain that plays backward is drawn hollow. The tag beside the title is the mode, or the shift page while shift is held. Top right: the source, the loop's length (loop mode), `REV` when reverse is above 0, and a small drawing of the grain's shape.

### The sample from the synth sampler (the default)

1. On the synth sound you want, pick `sampler` (shift and T1) and give it a sample as always: drop a lifted cut, record, or load a sound.
2. Pick `veffgranular` on the same sound. The page's top right says `SAMPLER` and the slot's number, and the overview is the sample.
3. For new material go back to `sampler`, drop or record, and return.

- OS 1.7.3+0 only, read only. When a check fails (another firmware, an address that does not look right) the file source plays instead.
- Where the sample ends: after a drop on the engine's own page, exactly the frames that drop rendered; for a slot the sampler loaded from a file, what the sampler's own count says; for a slot never loaded that holds sound all the same (a drop or a recording on the sampler's page), the buffer up to its last frame that is not silent, found a little each frame (the page says `READING THE SAMPLER` for a moment). The sampler writes its count only when it loads a file, so a drop made on the sampler's own page over a loaded sample plays with the old sample's length.
- A slot whose buffer is silent says `SAMPLER n EMPTY: LIFT, THEN DROP HERE` (unless a file plays).
- To switch this source off and play files only, put a file named `sampler.off` (any content) in the folder `veffgranular`. A `sampler.on` left from version 1 does nothing.

What is not known or not yet possible:

- A drop on the engine's page is not marked for the unit as a change of the sound: after a restart the slot may hold what the sampler last loaded. A drop made on the sampler's own page over a loaded sample plays with the loaded sample's length.
- The pack writes one line in the log for each key that goes down while its page is up and that it does not take, with the key's number.

- The probe showed, on one unit, that a slot's sample stays in memory while another engine plays on that slot and comes back the same after the unit restarts.
- The sampler's own start, end and loop points and root note are not found yet: the engine uses all of what was dropped or recorded and C4 as the root. Use position and tune.
- The saved sound does not carry the sample: it is a `dsynth` sound with the engine's values. After a power cycle the slot holds whatever the sampler last loaded.
- The sampler rewrites its buffer in place while it records or takes a drop. The engine notices the change and fades its grains out and starts again, so expect a hole in the sound while that happens, not a fault.

### The sample from a file in the pack's folder (when the slot's sampler is empty, or with `sampler.off`)

1. Connect the unit in disk mode. Next to `synth`, `drum` and `tapes` there is a folder `veffgranular`.
2. Put a sample in it, named with its number first: `1.wav`, `2 pad.aif`, and so on, up to `8`. WAV or AIFF/AIFC (`NONE` or `sowt`), 16, 24 or 32-bit PCM, mono or stereo, 8 to 192 kHz. At most 4 MiB (about 47 s mono or 23 s stereo at 16-bit, 44.1 kHz). A `smpl` (WAV) or `INST` (AIFF) chunk sets the root note.
3. Leave disk mode. Each sound plays file 1 until you press the 4th knob to pick another. The file is read when a sound that plays the engine needs it, and again each time disk mode closes.

With no file, a file that isn't one of these, or no memory for it, the engine is silent and the page says why. Only one file is in memory at a time.

### Its own sounds

Four sounds come with the pack and show in the sound list after the next start, in a folder `veffgranular`: `pad`, `freeze`, `shards` and `scan`. They are settings of the eight values, envelopes and an effect only (page B and the mode start where every sound does): a sound file cannot carry a sample, so each plays whatever the slot's sampler holds.

### Cost

The unit's limit for an engine is 40,000 cycles a voice's render; veffgranular declares 40,000. Measured on a unit with no sample loaded only: 7,300 cycles on average and 13,432 at most, never over. With a sample it is **not measured yet**. The estimate from the compiled inner loop: about 60 instructions a grain-frame with a stereo sample (45 mono), plus the reads of the sample in the unit's main memory, so about 30,000-36,000 cycles a render at the grain cap (3 stereo or 4 mono grains through the whole block). The worst case is cloud or high density at a high note with a stereo sample: the grains read far apart and each read can miss the cache. If the log's `engine: 'veffgranular' this period:` line shows renders over the declared cost, lower `ACTIVE_MOST_STEREO` / `ACTIVE_MOST_MONO` in `granular_core.h`.

Version 2's shape, reverse and the two random values add nothing a frame that could be counted: the shape is one comparison a grain-frame (which of two steps the window takes), a reversed grain runs the same loop downward, and the random values act once, when a grain starts. In the code compiled for the unit the four grain loops are 60 to 77 instructions long, against 69 to 81 in version 1 (counted in the compiler's output, not measured). A tone filter a grain was left out because it would cost every frame.

### Tested on a computer

`sh veffgranular/tests/run_tests.sh <folder>` builds the DSP and the file reader (`granular_core.h`, `sample_file.h`, which call nothing of the unit's) with the address and undefined-behaviour sanitizers and runs them: renders of each mode as WAV files into the folder, the pitch of a 440 Hz sine at three notes and a tune, silence in and silence out, no grain left after a release, two renders alike, mono and stereo, samples of 2 to 1,000 frames, a region moved and a sample replaced under a held note, invalid sources, and the reader on good files, every cut of them and 20,000 random ones. Version 2 adds: single grains over a constant sample at every shape, size and direction (no step steeper than a 16-frame edge allows, the top where the shape puts it), overlapping grains keeping the even bell's level, 148 reversed runs with a region that is not at 0 (no read outside it), a reversed grain shown to read a ramp downward, and the sampler's region from the fields the probe printed.

## Drum engine: veffchop

<img src="pictures/veffchop.png" alt="veffchop" width="480">

A drum engine, in the drum's own list of **engines** (shift and T1 on a drum sound), as `veffgranular` is a synth engine: it chops the drum sampler's sample into the 24 drum keys, by its transients, by taps while it plays (lazy chop, as on the OP-1 and the OP-XY), or into equal parts, and lets you edit, copy and paste each key. **Needs open-field 0.25 (base 43) or later**; an older base leaves it out (`nobody offers the name it needs, op1f_drum_engine_1`). OS 1.7.3+0 only.

**How to start.** On a drum sound that plays the drum sampler, shift and T1 and pick `veffchop`. The sound goes on playing its kit; T1 now shows veffchop's page instead of the sampler's. Picking the drum sampler or `dbox` again brings the unit's own page back. The sound's file keeps the pick; without the pack it loads as a plain drum sampler kit. Picked on a `dbox` sound it does nothing (pick the drum sampler there first).

**The page.** The whole sample's wave, a white line at each cut with the slice's number, moving as soon as a knob turns. Under it the 24 keys, each with its slice's number and colour (`-`: the key keeps the kit's own points). A key struck lights its slice and a pink marker runs across it. The tag after the title says how many slices, `ANALYSING n%`, or why nothing can be chopped. **Hold shift** and the columns of the shift-presses say what each press does.

| Knob | Turn | Press | Shift + turn | Shift + press |
| --- | --- | --- | --- | --- |
| 1 (blue) | MODE: TRANSIENT, LAZY, EQUAL | LAZY: arm / disarm | OFFSET 0..20 ms (cuts earlier) | |
| 2 (ochre) | SENS 0..100 (transient), PARTS 2..24 (equal) | LAZY: a cut here | GAP 20..500 ms (closer cuts merged) | |
| 3 (grey) | MAP: ORDER, WRAP, KIT, KIT+WRAP | | | EDIT the key last struck (`EDIT THIS SAMPLE`: key 1) |
| 4 (red) | | APPLY: writes the slices onto the keys | | UNDO: the kit's own points back |

In EDIT:

| Knob | Turn | Press | Shift + press |
| --- | --- | --- | --- |
| 1 | START | | COPY this key's sound |
| 2 | END (shown as the length) | | PASTE the copy onto the key last struck |
| 3 | ZOOM (whole sample down to 5 ms) | | LEAVE EDIT |
| 4 | NUDGE the whole key | SNAP start and end to zero crossings | UNDO the whole session |

- **TRANSIENT**: the onsets at least as strong as SENS asks (the strongest 23 when more pass), cut just before the hit. **EQUAL**: N equal parts.
- **LAZY**: turn to LAZY and press knob 1 (ARM): key 1 becomes the whole sample. Play key 1; while it plays, tap any other key (or press knob 2) wherever a slice should start: a cut appears there, on the nearest zero crossing. Press knob 4 to apply. Shift and knob 4 clears the taps; knob 1 again disarms.
- **MAP**: ORDER puts slice 1 on key 1 and on. KIT follows the stock layout: the two strongest low slices on keys 1-2 (kick), the two brightest on 9 and 11 (hats), the strongest middle one on 3-4 (snare), the rest in order. WRAP fills the keys past the last slice from slice 1 again; without it they keep the kit's own points.
- **EDIT**: strike a key, then shift and knob 3. Every change is written at once, so strike the key to hear it; striking another key edits that one.
- **COPY / PASTE** (in EDIT): copy a key's sound (up to 10 s stereo, 20 s mono), strike a key in this kit or in another drum sound with veffchop, and paste: the sound is written behind the sample's material, converted to the slot's mono or stereo, and that key plays it. The tag says `PASTED AND KEPT` once the unit has been asked to keep the sample. When the slot's room (882,000 stereo or 529,200 mono frames) is too small it says `NEEDS x MS MORE`.
- **Drop**: lift a cut on the tape, open veffchop's page and press drop: the base drops the cut into the drum sound's sample as the drum sampler's page does, and veffchop analyses it (`N SLICES`). Press knob 4 to apply. More in [`veffchop/DROP.md`](veffchop/DROP.md).
- Mono and stereo samples both work.
- APPLY, EDIT and PASTE write only each key's start and end; pitch, play mode, pan and volume are never touched. UNDO puts back the points the kit had at the first apply.

**What was tried on a unit** (one unit, OS 1.7.3, a test build of the drum engine's base): picking it, the page, the three modes, applying, EDIT, copy and paste, a drop and undo. Not known yet: whether a pasted sound past the length the kit was loaded with survives a save and a restart, and whether a stock save of the kit keeps the new points. Where the kit's points lie was read with `veffdrumprobe` (`veffdrumprobe/FINDINGS.md`).

**Tested on a computer** under the address and undefined-behaviour sanitizers: `OPEN_FIELD=<open-field-catalog, base 43 or later> sh veffchop/tests/run_tests.sh <folder>`: exact point conversion for every frame, onsets on synthetic loops with known hits, lazy cuts, equal parts, the mappings, the order of the writes, undo, the refusals, the work a frame, and the page as pictures. `veffchop/tests/build_pack.sh` builds the pack and refuses one that needs a name other than open-field's.

## Drum engine: veffdrumrack

<img src="pictures/veffdrumrack.png" alt="veffdrumrack" width="480">

A second drum engine in `veffchop.pack` (version 11): each of the 24 keys plays a WAV file you put on the unit, picked by hand or at random from its category. It lives in the same pack as veffchop so that the two share one copy: COPY a key on one page, PASTE it on the other. Two drum engines in one pack need base 47 or later (before it the base takes one drum engine, and veffdrumrack is left aside).

**Where the samples go.** Two ways, both read together:

- **The disk mode** (the COM key, as for any pack's folder): seven folders, `kicks`, `snares`, `hats`, `claps`, `percs`, `toms` and `fxhits`, one level of `.wav` files each, at most 64 a folder.
- **The bootloader's drive mode** (hold COM while switching on, then 3, then 2), for more: `user/pf/veffrack/<CATEGORY>/...`, any number of categories (32 in all), subfolders to any depth (6 levels). A category of the name of a disk-mode folder, with or without an `s` (`KICK`, `kicks`), is one category with it; any other is a category of its own (`CRASH`, `LOOPS`, ...). Folders whose names begin with `.` or `_` (a DAW's `_wfCache`) are left out. These are read with the firmware's own folder and file calls of OS 1.7.3, by address.

`veffchop/tools/rack_upload.py` copies a folder of yours (one subfolder a category) over USB with open-field's helper: `--mode mtp` picks `--per` files a category at random into the disk-mode folders (subfolders go into the file's name), `--mode drive` copies the whole tree. `--local-only` takes only the files already on the computer (a cloud folder: no download). Run `~/Desktop/open-field/stop-ptpcamerad.sh`, or anything that keeps macOS's ptpcamerad off the unit, while it copies.

**How to start.** On a drum sound that plays the drum sampler, shift and T1 and pick `veffdrumrack`. The page lists the files (`LISTING`), then shows the 24 keys, each with its category's first letter, the selected key in pink and its file above. A dot over a key shows what sounds now, a bigger pink one where a key just began: the keyboard, the sequencer, anything that plays the kit.

| Knob | Turn | Press | Shift and press |
| --- | --- | --- | --- |
| Blue | the selected key's category | a random file of it on the key | COPY the key's sound |
| Ochre | the file in the category (it loads once the knob rests; strike the key to hear it) | | PASTE the copy onto the key |
| Grey | the selected key (striking a key selects it too) | | list the folders again |
| Red | | RANDOMIZE: every key a random file of its own category | the default layout of categories |

`ANY`, the last category, is every file of the categories only the drive mode's tree has (crashes, fills, loops, ...): a key on `ANY` takes a file of any of them. The default layout: kicks, snares, claps, hats, percs and toms over keys 1 to 20, `fxhits` on 21 and 22, `ANY` on 23 and 24.

**What it does to the kit.** The drum sound's sample is cut into 24 equal parts, 0.83 s a key in a stereo kit; a key's file is decoded into its part (PCM 8, 16, 24 or 32 bit, or 32-bit float, any channels and rate, taken to 44.1 kHz), cut with a short fade where longer, and the key's start and end are set to it. After a load the unit is asked to keep the sample (as after veffchop's paste), at the next knob turn or press on the page. The assignment (each key's category and file) is kept in the pack's private folder, `rack.txt`. Keys with no file go on playing what the kit had there.

**What was tried on a unit** (one unit, OS 1.7.3, base 49): the disk-mode folders and the drive mode's tree, picking files and RANDOMIZE. In the emulator [op1emu](https://github.com/atticusmas/op1emu): `ANY`, the dots, copy and paste between keys, 8-, 16- and 24-bit, 48 kHz and float files, and the merge of a tree's category with a disk-mode folder.

## Thumbnails

`thumbs/<name>.png`: each pack's shape alone, 300×240 with transparency, for the catalog.

## Install

Pick a pack on the open-field install page, or copy its `.pack` into the unit's `packs` folder beside `base.pack`.

## Build

Each folder builds inside an open-field 0.12 checkout, placed at `veff/<name>/`. For example:

```bash
python3 -I tools/pack_build.py build3 --recipe veff/veffbode/recipe.json --profile profiles/op1f-1.7.3.json --out veffbode.pack
python3 -I tools/pack_build.py check --pack veffbode.pack
```

What else is in the folders:
- `veff_ui.h` is the shared page: layout, stroke font and icons. It is the same in every folder, so each pack builds on its own.
- `<name>.svg.make` is a plain black page. It stands in for the base's effect page, so the pack paints the whole screen.
- The table generators (`make_tables.py`, `gen_tables.py`) write the `*_tables.h` files.
- `veffgraindelay/tests/` holds a host test of the sound and the page, built with the address and undefined-behaviour
  sanitizers. From the open-field checkout, with the folder at `veff/veffgraindelay/`:

```bash
sh veff/veffgraindelay/tests/run_tests.sh /tmp/veffgraindelay-renders
```

  It checks the plain delay, the tempo sync, mix 0, silence, the tails at the most feedback, the grain edges and
  determinism, and writes WAV files of test sounds through several settings and the page as PNG into that folder.


`veffgranular` builds with `OPEN_FIELD=<an open-field 0.14 checkout> sh veffgranular/tests/build_pack.sh` (`gen_tables.py` writes `veffgranular_tables.h`). The script refuses a pack that needs any name but open-field's own (`op1f_...`): the unit has no C library, and a struct copied as a whole or a division can make the compiler call `memcpy`, `memset` or a libgcc routine, for which the loader leaves the pack out at the start ("nobody offers the name it needs"). `tools/pack_build.py check` prints such a name in its line `wants:` and does not fail. Version 5 was lost to this on a unit; version 6 needs `op1f_level_10`, `op1f_list`, `op1f_log`, `op1f_memory`, `op1f_page_stand_in`, `op1f_paint_box`, `op1f_paint_line`, `op1f_param_get`, `op1f_param_heard`, `op1f_param_set`, `op1f_read`, `op1f_riding`, `op1f_value_get`, `op1f_value_set` and nothing else.
