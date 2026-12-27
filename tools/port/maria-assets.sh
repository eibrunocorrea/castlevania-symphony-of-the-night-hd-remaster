#!/usr/bin/env bash
# Generates what playable Maria needs out of the European PSP disc: the headers
# in src/maria/gen, voices included. All of it is ignored by git, so CMake calls
# this script whenever something is missing.
#
#   7z x -y sotn.pspeu.iso -odisks/pspeu    (once, if disks/pspeu is empty)
#   tools/port/maria-assets.sh
#
# Only the segments of maria.bin are extracted. Running the whole
# config/assets.pspeu.yaml would overwrite the US data of other overlays.
set -euo pipefail
cd "$(dirname "$0")/../.."
export PATH="$HOME/.cargo/bin:$PATH"

psp=disks/pspeu/PSP_GAME/USRDIR/res/ps
yaml=assets/maria/assets.maria.yaml
[ -f "$psp/PSPBIN/maria.bin" ] || { echo "missing $psp/PSPBIN/maria.bin" >&2; exit 1; }
mkdir -p assets/maria/vab

awk '/^  - target:/ { keep = /\/maria\.bin$/ } NR <= 2 || keep' \
    config/assets.pspeu.yaml > "$yaml"
# the pickups that replace Richter's subweapons are 32 frames that only the PSP
# has, at the end of a sprite set that is otherwise the same as the US one
cat >> "$yaml" <<YAML
  - target: $psp/PSPBIN/dra.bin
    asset_path: assets/maria
    src_path: src/maria
    splat_config_path: config/splat.pspeu.dra.yaml
    segments:
      - start: 0
        vram: 0x090DC980
        assets:
          - [0x0, skip]
          - [0x8FED0, spriteset, maria_pickups_spr]
          - [0x922F8, skip]
YAML
./sotn.sh extract-assets "$yaml"
./sotn.sh build-assets "$yaml"

CARGO_TARGET_DIR="${CARGO_TARGET_DIR:-assets/maria/cargo}" cargo run --quiet \
    --release --manifest-path tools/maria-sfx/Cargo.toml -- \
    build "$psp/snd_e/SE/sd_mar2.spk" assets/maria/vab
xxd -i < assets/maria/vab/SD_RIH.VH > src/maria/gen/voices_vh.h
xxd -i < assets/maria/vab/SD_RIH.VB > src/maria/gen/voices_vb.h
