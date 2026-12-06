#!/bin/sh
# Builds vefftransient.pack from this repository into its root, inside a temporary root of links to an open-field-catalog
# checkout (base 44 or later; nothing is written into the checkout), and REFUSES a pack that needs a name which is
# not open-field's:
#   OPEN_FIELD=<the open-field-catalog checkout> sh vefftransient/tests/build_pack.sh
# The unit has no C library. A struct assigned or initialised as a whole, or a division, can make the compiler call
# memcpy, memset or a libgcc routine; the loader then leaves the pack out ("nobody offers the name it needs").
# tools/pack_build.py check prints such a name in its line "wants:" and does not fail, so this script looks twice:
# at the compiler's assembly (tests/needs.py) and at that line.
set -e
export PATH=/usr/bin:/bin:/usr/sbin:/sbin:/usr/local/bin:/opt/homebrew/bin:$PATH
WT="$(cd "$(dirname "$0")/../.." && pwd)"
OF="${OPEN_FIELD:?set OPEN_FIELD to an open-field-catalog checkout}"; OF="$(cd "$OF" && pwd)"
W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
for d in tools module profiles linker open-xy; do ln -s "$OF/$d" "$W/$d"; done
mkdir -p "$W/veff" "$W/out" "$W/build"; ln -s "$WT/vefftransient" "$W/veff/vefftransient"
cd "$W"
python3 -I tools/pack_build.py card --recipe veff/vefftransient/recipe.json --out veff/vefftransient/vefftransient_card.s
python3 -I tools/pack_build.py pictures --recipe veff/vefftransient/recipe.json --out veff/vefftransient/vefftransient_pictures.s
python3 -I tools/pack_build.py build3 --recipe veff/vefftransient/recipe.json --profile profiles/op1f-1.7.3.json --out "$W/out/vefftransient.pack" --build-dir "$W/build" | tail -1
python3 -I veff/vefftransient/tests/needs.py "$W/build/vefftransient.cpp.s"
python3 -I tools/pack_build.py check --pack "$W/out/vefftransient.pack" > "$W/check.txt"
grep '^wants:' "$W/check.txt"
if grep '^wants:' "$W/check.txt" | sed 's/^wants: *//' | tr ',' '\n' | sed 's/^ *//' | grep -v '^op1f_[a-z0-9_]*$' | grep -q .; then
  echo "REFUSED: the pack wants a name that is not open-field's"; exit 1
fi
cp "$W/out/vefftransient.pack" "$WT/vefftransient.pack"
shasum -a 256 "$WT/vefftransient.pack"; stat -f %z "$WT/vefftransient.pack"
