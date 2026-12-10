# veffgranular

A granular sample synth in the synth's list of engines. Each key plays grains of one sample, pitched from the note. It plays the sample the synth sampler already holds for the sound, so you work the sampler's way: drop, record or load, then switch to grains.

![The veffgranular page](page.png)

## Start

1. On a synth sound, pick **sampler** (`shift` + `T1`) and give it a sample as always: drop a lifted cut, record, or load a sound.
2. `shift` + `T1` again and pick **veffgranular** on the same sound.
3. Press `T1` for its page. Top right says **SAMPLER** and the slot; the overview is the sample.

> OS 1.7.3 only. A slot with no sample falls back to a file from the pack's folder (below).

## Drop straight onto it

Lift one track on the tape, open the engine's page and press `drop`. The page says **DROPPING**, then **DROPPED**, and the grains play the cut.

## The knobs

- `blue`: position, 0..100% of the sample
- `ochre`: size, 5 ms..1 s
- `grey`: density, 0.5..5 grains at once
- `orange`: spray, 0..2 s around the position

The page draws the sample, the position and the spray's reach, and every grain as a pink stroke. A grain playing backward is hollow.

## Modes and presses

press `blue`

steps the mode:

- **classic**: grains start at the position, each pushed by a random spray
- **loop**: grains follow a play head that loops a short region; press `grey` for its length: free, or 1/16 to 2 bars of the tempo
- **cloud**: each grain's spacing, size, pitch and pan are random

Other presses: `ochre` puts shape back to 0, `orange` picks the next file (1..8).

## Shift pages A and B

hold `shift`, press `blue`

steps between the two shift pages. The tag says **SHIFT A** or **SHIFT B**.

### Page A

- `blue`: scan, -2x..+2x: the position travels through the sample, backward below 0
- `ochre`: shape: -100 a pluck, 0 an even bell, +100 a swell with a sharp end
- `grey`: tune, -24..+24 semitones
- `orange`: reverse, 0..100%: the chance that a grain plays backward

### Page B

- `blue`: spread, pan and a little detune between grains
- `ochre`: volume
- `grey`: pitch random, each grain up to ±12 semitones off
- `orange`: level random, each grain quieter by a random part

hold `shift`, press `ochre`, `grey` or `orange`

puts that page's value back.

## Samples from files

1. Connect the unit in disk mode. Beside **synth**, **drum** and **tapes** there is a folder **veffgranular**.
2. Put samples in it named with their number first: **1.wav**, **2 pad.aif**, up to **8**. WAV or AIFF, mono or stereo, at most 4 MiB.
3. Leave disk mode. Press `orange` on the page to pick another file.

To play files only, put a file named **sampler.off** in that folder.

## Its own sounds

Four sounds come with the pack in a sound folder **veffgranular**: pad, freeze, shards and scan. Each plays whatever the slot's sampler holds.
