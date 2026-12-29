#!/bin/sh
# Builds the mod and puts it in btm's mod store. Prints the mod's digest.
# The units' models, scripts and pictures are made from your own game files, so nothing in dist/ may be shared or committed.
# BTM is the btm checkout (its tools), LLVM and WASM_TOOLS the compiler and wasm-tools 1.262.0, STORE the mod store.
set -eu
cd "$(dirname "$0")"
BTM=${BTM:-../btm}
LLVM=${LLVM:-$HOME/.local/opt/llvm-22.1.8/bin}
[ -n "${WASM_TOOLS:-}" ] || WASM_TOOLS=$(find "$HOME/.local/opt/wasm-tools-1.262.0" -name wasm-tools -type f | head -1)
export WASM_TOOLS
STORE=${STORE:-$HOME/.local/share/btm/store}
mkdir -p work/files
uv run -q --no-project python factories.py header > work/factories.h
"$LLVM/clang" --target=wasm32-unknown-unknown -mcpu=mvp -msign-ext -mmutable-globals -O2 -fPIC -fvisibility=hidden -ffreestanding -fno-builtin -nostdlib \
  -Wall -Wextra -Werror -Wno-int-to-pointer-cast -Wno-pointer-to-int-cast -c slots.c -o work/slots.o
"$LLVM/wasm-ld" --experimental-pic -shared --no-entry --gc-sections --strip-all --export=on_frame --export=on_created --export=on_damage --export=on_destroyed --export=on_finished --export=on_level --export=on_fired --export=on_may_fire --export=on_hurt \
  --export=g_game --export=g_simGlobals --export=g_extTdf --export=g_blockBase --export=g_modRegion work/slots.o -o work/linked.wasm
"$WASM_TOOLS" strip -a work/linked.wasm -o work/stripped.wasm
uv run -q --no-project python -I "$BTM/tools/wasm_nan.py" work/stripped.wasm -o work/nan.wasm
rm -rf dist/mod
mkdir -p dist/mod/objects3d dist/mod/scripts dist/mod/roulette dist/mod/weapons
{ uv run -q --no-project python factories.py lua; cat mod/panel.lua; } > dist/mod/panel.lua
uv run -q --no-project python -I "$BTM/tools/wasm_fuel.py" work/nan.wasm -o dist/mod/slots.wasm
uv run -q --no-project python -I "$BTM/tools/wasm_nan.py" dist/mod/slots.wasm --check
# a unit's files take about ten seconds, so they are made again only when what makes them is newer
shared=$(ls -t make_files.py art/parts.py art/view.py factories.py | head -1)
stale= units=$(ls units/*.py)
for u in $units; do
  n=$(basename "$u" .py)
  if [ ! -e "work/files/$n.gaf" ] || [ "$u" -nt "work/files/$n.gaf" ] || [ "$shared" -nt "work/files/$n.gaf" ]; then stale="$stale $n"; fi
done
[ -z "$stale" ] || uv run -q --no-project --with numpy --with pillow make_files.py work/files $stale >&2
[ work/files/dice15.pcx -nt art/plates.py ] || uv run -q --no-project --with numpy --with pillow make_files.py --panel work/files
for u in $units; do
  n=$(basename "$u" .py)
  o=$(cat "work/files/$n.object")
  cp "work/files/$n.3do" "dist/mod/objects3d/$o.3do"; cp "work/files/$n.cob" dist/mod/scripts/; cp "work/files/$n.gaf" dist/mod/roulette/
done
cp work/files/buy?.pcx work/files/roll?.pcx work/files/door?.pcx work/files/dice*.pcx dist/mod/roulette/
cp roulette.tdf dist/mod/weapons/
uv run -q --no-project --with numpy --with pillow crate.py dist/mod
uv run -q --no-project --with numpy dastardly.py dist/mod >&2
uv run -q --no-project python manifest.py dist/mod
uv run -q --no-project python -I "$BTM/tools/mod_store.py" --fix "$STORE" dist/mod
