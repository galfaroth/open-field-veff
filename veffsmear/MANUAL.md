# veffsmear

A spectral smear, ported from the OP-XY's Spectral Smear: it holds and blurs the spectrum, so notes melt into a sustained, glassy wash. 128 samples of latency.

![The veffsmear page](page.png)

## Pick it

On a sound: `shift` + `T3`, then turn `blue` to **veffsmear**.

On the master: `mixer`, then `T3` and the master's list of effects.

It is also on every wagon of fx train. `T3` switches it off and on; a sound saved without the pack plays dry.

## The knobs

- `blue`: smear, the spectral memory: how long the spectrum is held
- `ochre`: spread, blurs each frequency into its neighbours
- `grey`: tone, a darkening tilt
- `orange`: level, the wet

Press a knob to reset it: smear, spread and tone to 0, level to 100.

## Dry

hold `shift`, turn `blue`

sets **dry**, 0..100%, kept with the sound. It starts at 0: the effect is all wet, as the OP-XY's send return is. Turn it up to keep the original under the smear; it is delayed by the same 128 samples, so they do not comb.

hold `shift`, press `blue`

puts dry back to 0.

> For a blend under the original, raise dry and lower level.
