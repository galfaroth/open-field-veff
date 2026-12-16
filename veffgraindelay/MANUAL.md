# veffgraindelay

A grain delay: incoming sound goes into a stereo delay line, and grains read from it, each with its own place, pitch and side. It starts as an octave-up shimmer on the eighth note.

![The veffgraindelay page](page.png)

## Pick it

On a sound: `shift` + `T3`, then turn `blue` to **veffgraindelay**.

On the master: `mixer`, then `T3` and the master's list of effects.

It is also on every wagon of fx train. `T3` switches it off and on; a sound saved without the pack plays dry.

## The knobs

- `blue`: pitch, -24..+24 semitones
- `ochre`: spray, 0..500 ms of random read place
- `grey`: feedback, 0..95
- `orange`: mix

The page draws the delay line, the grains as pink bells over where they read, and their echoes.

## Pitch: snap and fine

In **snap** (the start), one click of `blue` is one semitone: every step from -24 to +24, and +5, +7, +12 exact. Each grain's random pitch is in whole semitones too.

press `blue`

switches to **fine**: the page shows **PITCH FINE** and the pitch to the cent (**+7.03**), and one click is one cent. Press again for snap, which rounds to the nearest semitone. The mode is kept with the sound.

> Set the interval in snap, then press `blue` and nudge a few cents for a detuned shimmer.

## With shift held

Hold `shift` and the knobs turn a second set of values, kept with the sound when you save it. The page shows the set you are turning: a pink **SHIFT** tag beside the title.

- `blue`: delay, 2/1..1/64 of the tempo, then 0..1000 ms
- `ochre`: freq, the grain rate, 1..150 Hz
- `grey`: random, each grain's random pitch, up to ±12 semitones
- `orange`: spread, each grain's random side

## Presses

- press `ochre`: spray to 0
- press `grey` or `orange`: feedback or mix back to the start

hold `shift`, press `blue`, `ochre` or `grey`

puts delay, freq or random back to the start.

hold `shift`, press `orange`

switches **reverse**: every grain reads backward, and the page shows **rev**.

## Good to know

- A grain pitched up starts further back so it never passes the write place: with pitch up, the echo comes a little later than the delay.
- The shortest delay is 2.9 ms.
- On fx train's wagons the pitch knob moves as it does on a sound, and each wagon keeps its own snap or fine and its shift values.
