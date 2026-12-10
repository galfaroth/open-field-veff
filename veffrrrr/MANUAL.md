# veffrrrr

A two-stage distortion in series: drive and tilt, then stage 1, then stage 2, then the output, with a feedback loop back to the input. Each stage is a shaper followed by a filter. It starts gently, with mix at 15%.

![The veffrrrr page](page.png)

## Pick it

On a sound: `shift` + `T3`, then turn `blue` to **veffrrrr**.

On the master: `mixer`, then `T3` and the master's list of effects.

It is also on every wagon of fx train. `T3` switches it off and on; a sound saved without the pack plays dry.

## The knobs

- `blue`: drive, 0..36 dB
- `ochre`: s1, stage 1's amount
- `grey`: s2, stage 2's amount
- `orange`: mix, 15% at the start

Press a knob to put its value back to the start.

## Four shift pages

Hold `shift` and the knobs turn one of four pages. The page's name is beside the title.

hold `shift`, press `blue`

steps to the next page: S1, S2, FB, OUT, then S1 again.

### S1 and S2: the two stages

- `blue`: shape: sine, diode, fold, rect, crush or noise
- `ochre`: bias, -50..50
- `grey`: filter: lp, bp, hp or comb
- `orange`: the filter's freq, 30 Hz..18 kHz

### FB: the feedback

- `blue`: amount, 0..100
- `ochre`: time, 1/2..1/64 of the tempo, then 1..1000 ms
- `grey`: lp, the loop's low-pass
- `orange`: tone, tilts the input dark or bright

### OUT

- `blue`: out, -24..+12 dB

hold `shift`, press `orange`

on S1 or S2 steps that filter's resonance, r0..r7.

## The feedback gate

The feedback only sings while sound comes in. A gate closes it about 0.4 s after the input goes quiet, so it never runs away.

> At heavy settings it is one of the hungriest effects. If the unit switches it off under load, lower the stages or run it on fewer sounds.
