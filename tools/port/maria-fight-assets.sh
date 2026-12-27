#!/usr/bin/env bash
# Generates what the fight against Maria needs out of the European PSP disc: the
# headers of her in src/st/cen/gen and the voices of its scene. All of it is
# ignored by git, and the fight is left out of the build when it is missing.
#
#   7z x -y sotn.pspeu.iso -odisks/pspeu    (once, if disks/pspeu is empty)
#   tools/port/maria-assets.sh              (once, her voice in the fight)
#   tools/port/maria-fight-assets.sh        (needs ffmpeg for the voices)
set -euo pipefail
cd "$(dirname "$0")/../.."

psp=disks/pspeu/PSP_GAME/USRDIR/res/ps
yaml=assets/st/cen/assets.maria-fight.yaml
[ -f "$psp/PSPBIN/cen.bin" ] || { echo "missing $psp/PSPBIN/cen.bin" >&2; exit 1; }
mkdir -p assets/st/cen

# only her part of cen.bin: the rest would take the place of the US data
awk '/^  - target:/ { keep = /\/cen\.bin$/ }
     (NR <= 2 || keep) && !/cutscene_script_/' config/assets.pspeu.yaml > "$yaml"
./sotn.sh extract-assets "$yaml"
./sotn.sh build-assets "$yaml"
python3 -I tools/port/maria_fight.py "$psp" src/maria/gen src/st/cen/gen
