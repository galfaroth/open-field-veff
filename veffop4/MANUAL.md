# veff op-4

A four-operator FM synth in the spirit of Operator. Four operators A..D with their own wave, ratio, level and envelope; eleven algorithms; a filter with its own envelope; an LFO; a pitch envelope. Twelve sounds come with it.

![The veff op-4 page](page.png)

## Pick it

On a synth sound: `shift` + `T1`, then pick **veffop-4**. Press `T1` for its page.

## Sections

The page is thirteen sections, shown as dots at the top right:

MAIN, OSC A, ENV A, OSC B, ENV B, OSC C, ENV C, OSC D, ENV D, FILTER, F ENV, LFO, PITCH.

`T1`

steps to the next section. Each has four values on the knobs and four more with `shift` held.

- On MAIN, press `blue`, `ochre`, `grey` or `orange` to jump to OSC A, OSC B, FILTER or LFO.
- On any other section, a press of a knob goes back to MAIN.

## MAIN

- `blue`: algorithm, 1..11
- `ochre`: FM, the modulators' levels, x0..x2
- `grey`: cutoff
- `orange`: resonance

With `shift`: time (every envelope faster or slower), tone, volume and **patch**. Turning patch loads one of the twelve sounds: init, e piano, bell, bass, brass, pad, pluck, metal, organ, growl, kick, lead.

MAIN draws the algorithm: carriers pink, modulators white, lit by their envelopes. These eight values are the unit's own, so its LFOs can move them.

## The sections

| Section | Knobs | With shift |
|---|---|---|
| OSC A..D | wave, coarse, fine, level | fixed, feedback, velocity, key |
| ENV A..D | attack, decay, sustain, release | initial, peak, loop, phase |
| FILTER | type, slope, drive, key | envelope, velocity, LFO |
| F ENV | attack, decay, sustain, release | initial, peak, loop |
| LFO | wave, rate, sync, retrigger | to pitch, to filter, to levels, to osc |
| PITCH | amount, attack, decay, initial | end, to osc, transpose, fine |

- Waves: sine, saw, square and triangle with 3..64 harmonics, noise.
- Envelope loops: none, loop, beat, sync, trig.
- Filters: low, high, band pass, notch, 12 or 24 dB.

Everything past MAIN is kept with the sound by the pack.

> Start from one of the twelve sounds (on MAIN, hold `shift` and turn `orange`), then shape it section by section.
