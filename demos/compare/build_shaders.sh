#!/usr/bin/env bash
# Compiles the shared shaders and each technique's shaders to gen/<name>_gsh.h with wiiu-shaderc.
set -euo pipefail
cd "$(dirname "$0")"
: "${SDLPROJ:?set SDLPROJ to your wiiu-sdl3-gx2 checkout}"
CORE=../../core
python3 -I $CORE/adapt_gsr.py
mkdir -p gen
build() {   # <fragment> <name>
  "$SDLPROJ/tools/wiiu-shaderc" -q -vs $CORE/common/full.vert -fs "$1" -o "gen/$2.gsh"
  { echo "static const unsigned char $2_gsh[] __attribute__((aligned(64))) = {"; xxd -i < "gen/$2.gsh"; echo "};"; } > "gen/$2_gsh.h"
}
for n in scene scene_t0 scene_t1 scene_t2 bilinear present; do build shaders/$n.frag $n; done
build $CORE/fsr1/easu.frag fsr1_easu
build $CORE/fsr1/rcas.frag fsr1_rcas
build $CORE/sgsr1/sgsr1.frag sgsr1_sgsr1
build $CORE/sgsr2/convert.frag sgsr2_convert
build $CORE/sgsr2/upscale.frag sgsr2_upscale
build $CORE/n3ko/fused.frag n3ko_fused
