# veffchop and veffdrumrack

Two drum engines in one pack. **veffchop** chops the drum sampler's sample into the 24 keys by its hits, by your taps, or into equal parts. **veffdrumrack** puts a WAV file of your own on each key, picked by hand or at random. COPY a key on one page and PASTE it on the other.

![The veffchop page](page.png)

## Pick veffchop

On a drum sound that plays the drum sampler: `shift` + `T1`, then pick **veffchop**. Press `T1` for its page.

The page shows the sample's wave with a white line at each cut, and the 24 keys under it, each with its slice. Picking the drum sampler again brings the unit's own page back.

> Needs open-field 0.25 or later, OS 1.7.3.

## Chop

- `blue`: mode: TRANSIENT, LAZY or EQUAL
- `ochre`: SENS 0..100 (transient) or PARTS 2..24 (equal)
- `grey`: map: ORDER, WRAP, KIT, KIT+WRAP

press `orange`

**APPLY**: writes the slices onto the keys. `shift` + `orange` is **UNDO**: the kit's own points back.

With `shift`, `blue` turns OFFSET (cut up to 20 ms earlier) and `ochre` GAP (closer cuts merged).

- **KIT** map: the strongest low slices go on the kick keys, the brightest on the hats, the strongest middle one on the snare.
- **WRAP**: keys past the last slice start again from slice 1.

## Lazy chop

1. Turn `blue` to **LAZY** and press `blue` to arm: key 1 becomes the whole sample.
2. Play key 1. While it plays, tap any other key (or press `ochre`) where a slice should start.
3. Press `orange` to apply.

`shift` + `orange` clears the taps; `blue` again disarms.

## Edit one key

Strike a key, then `shift` + `grey`.

- `blue`: start
- `ochre`: end, shown as the length
- `grey`: zoom, the whole sample down to 5 ms
- `orange`: nudge the whole key

Press `orange` to snap start and end to zero crossings. Every change is written at once: strike the key to hear it.

In EDIT, `shift` + `blue` copies the key's sound, `shift` + `ochre` pastes the copy onto the key last struck, `shift` + `grey` leaves, `shift` + `orange` undoes the session.

## Drop a cut

Lift a cut on the tape, open veffchop's page and press `drop`. The cut goes into the kit's sample and veffchop analyses it. Press `orange` to apply.

## veffdrumrack

![The veffdrumrack page](drumrack.png)

On a drum sound that plays the drum sampler: `shift` + `T1`, then pick **veffdrumrack**. The page lists your files, then shows the 24 keys with their category's first letter. Dots over the keys show what is sounding.

- `blue`: the selected key's category; press for a random file of it
- `ochre`: the file in the category; it loads once the knob rests
- `grey`: the selected key (striking a key selects it too)
- `orange`: press to **RANDOMIZE** every key from its own category

With `shift`: press `blue` to COPY, `ochre` to PASTE, `grey` to list the folders again, `orange` for the default layout.

> Needs base 47 or later.

## Your samples for the rack

Connect the unit in disk mode (`shift` + `COM`). Seven folders are there: **kicks**, **snares**, **hats**, **claps**, **percs**, **toms**, **fxhits**. Put WAV files straight into them, at most 64 a folder, no subfolders.

For more, the bootloader's drive mode takes a whole tree: **user/pf/veffrack/CATEGORY/...**, any categories, subfolders included. Categories only the tree has show on keys as **ANY**.

- Any WAV: 8 to 32 bit or float, any rate, mono or stereo.
- The kit's sample is cut into 24 parts, about 0.83 s a key in a stereo kit; longer files are cut with a short fade.
