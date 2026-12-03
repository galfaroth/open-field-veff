#!/usr/bin/env python3
"""Puts drum samples on the unit for veffdrumrack, over USB with open-field's helper (UsbDisk).

  python3 -I veffchop/tools/rack_upload.py --source DIR --mode mtp   [--per 15] [--seed 1] [--dry]
  python3 -I veffchop/tools/rack_upload.py --source DIR --mode drive [--per 0]           [--dry]

DIR holds one folder a category (KICK, SNARE, HATS, ...), each with .wav files at any depth.

--mode mtp: the unit in its disk mode (the COM key; the top shows `packs` and the rack's folders). The seven shown
  folders are kicks snares hats claps percs toms fxhits; a category goes to the one of its name with or without an s
  (KICK -> kicks). Those folders take one level of files, so a file's subfolders go into its name
  (808/Kick 1.wav -> 808_Kick 1.wav), at most 39 characters. `--per` files a category, picked at random (0: all,
  but the disk mode shows 64 a folder at most).
--mode drive: the bootloader's drive mode (hold COM while switching on, 3, 2; the top shows `user`). The whole tree
  goes to user/pf/veffrack/<CATEGORY>/..., any category, any depth. `--per` 0 (the default) copies all.

Folders and names that begin with '.' or '_' (a DAW's _wfCache) and files that are not .wav are left out. A file
already on the unit with the same name and size is not sent again. Run ~/Desktop/open-field/stop-ptpcamerad.sh in
the background while it copies.
"""
import argparse
import importlib.util
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
HELPER = os.path.join(HERE, '..', '..', '..', 'open-field-catalog', 'builder', 'open-field-helper.py')
MTP = ['kicks', 'snares', 'hats', 'claps', 'percs', 'toms', 'fxhits']
TREE = 'user/pf/veffrack'
NAME_MOST = 39


def stem(a, b):
    a, b = a.lower(), b.lower()
    return a == b or a + 's' == b or b + 's' == a


def files_of(source):
    """{category: [relative path inside the category]}"""
    out = {}
    for cat in sorted(os.listdir(source)):
        top = os.path.join(source, cat)
        if cat.startswith(('.', '_')) or not os.path.isdir(top):
            continue
        found = []
        for root, dirs, files in os.walk(top):
            dirs[:] = sorted(d for d in dirs if not d.startswith(('.', '_')))
            for f in sorted(files):
                if f.lower().endswith('.wav') and not f.startswith(('.', '_')):
                    found.append(os.path.relpath(os.path.join(root, f), top))
        if found:
            out[cat] = found
    return out


def flat(rel):
    name = rel.replace(os.sep, '_')
    if len(name) > NAME_MOST:
        base = name[:-4]
        name = base[len(base) - (NAME_MOST - 4):] + name[-4:]
    return name


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--source', required=True)
    ap.add_argument('--mode', choices=['mtp', 'drive'], required=True)
    ap.add_argument('--per', type=int, default=None)
    ap.add_argument('--seed', type=int, default=1)
    ap.add_argument('--dry', action='store_true', help='say what would go where, open nothing')
    ap.add_argument('--local-only', action='store_true', help='only files already on this computer (a cloud folder: no download)')
    ap.add_argument('--pack', help='mtp mode: this pack file into `packs` first, read back against its SHA-256')
    a = ap.parse_args()
    per = a.per if a.per is not None else (15 if a.mode == 'mtp' else 0)
    cats = files_of(a.source)
    rnd = random.Random(a.seed)
    plan = []                                            # (local, folder on the unit, name)
    for cat, rels in cats.items():
        if a.local_only:
            rels = [r for r in rels if os.stat(os.path.join(a.source, cat, r)).st_blocks > 0]
        pick = rels if not per or per >= len(rels) else sorted(rnd.sample(rels, per))
        if a.mode == 'mtp':
            folder = next((m for m in MTP if stem(m, cat)), None)
            if not folder:
                print('left out: %s (no disk-mode folder; the drive mode takes it)' % cat)
                continue
            seen = set()
            for rel in pick:
                name = flat(rel)
                if name in seen:
                    continue
                seen.add(name)
                plan.append((os.path.join(a.source, cat, rel), folder, name))
        else:
            for rel in pick:
                parts = rel.split(os.sep)
                plan.append((os.path.join(a.source, cat, rel), '/'.join([TREE, cat] + parts[:-1]), parts[-1]))
    print('%d files, %d MB' % (len(plan), sum(os.path.getsize(p) for p, _, _ in plan) >> 20))
    if a.dry:
        for p, f, n in plan[:40]:
            print('  %s/%s' % (f, n))
        return 0
    spec = importlib.util.spec_from_file_location('helper', HELPER)
    h = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(h)
    disk = h.UsbDisk(note=print)
    try:
        top = {n for n, _, _ in disk.children('')}
        if a.mode == 'mtp' and 'packs' not in top:
            print('the unit is not in its disk mode (no `packs` at the top): %s' % sorted(top)); return 1
        if a.mode == 'drive' and 'user' not in top:
            print('the unit is not in the drive mode (no `user` at the top): %s' % sorted(top)); return 1
        known = {}
        if a.pack and a.mode == 'mtp':
            import hashlib, tempfile
            name = os.path.basename(a.pack)
            disk.write(a.pack, 'packs', name)
            back = os.path.join(tempfile.mkdtemp(), name)
            disk.read('packs/' + name, back)
            same = hashlib.sha256(open(a.pack, 'rb').read()).hexdigest() == hashlib.sha256(open(back, 'rb').read()).hexdigest()
            print('packs/%s written, read back %s' % (name, 'the same' if same else 'DIFFERENT'))
            if not same:
                return 1
        if a.mode == 'mtp':
            missing = sorted({f for _, f, _ in plan} - top)
            if missing:
                print('the disk mode shows no %s yet: the new pack makes them at its first start; restart the unit, open '
                      'the disk mode again and run this once more' % ', '.join(missing))
                return 0

        def listing(folder):
            if folder not in known:
                known[folder] = {n: (d, s) for n, d, s in disk.children(folder)}
            return known[folder]

        def ensure(folder):
            parts = folder.split('/')
            for i in range(1, len(parts) + 1):
                here, above = '/'.join(parts[:i]), '/'.join(parts[:i - 1])
                if parts[i - 1] not in listing(above):
                    disk.make_folder(above, parts[i - 1])
                    known[above][parts[i - 1]] = (True, 0)
                    known[here] = {}
        sent = skipped = 0
        for i, (local, folder, name) in enumerate(plan):
            if a.mode == 'drive':
                ensure(folder)
            there = listing(folder).get(name)
            if there and not there[0] and there[1] == os.path.getsize(local):
                skipped += 1
                continue
            disk.write(local, folder, name)
            known[folder][name] = (False, os.path.getsize(local))
            sent += 1
            print('[%d/%d] %s/%s' % (i + 1, len(plan), folder, name))
        print('sent %d, already there %d' % (sent, skipped))
    finally:
        disk.close()
    return 0


if __name__ == '__main__':
    sys.exit(main())
