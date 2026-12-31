#!/bin/sh
# Build the browser demo in demo/dist. Build MierComputer first, see README.md.
# Set SIMAVR and EMCC to use another simavr checkout or Emscripten compiler.
set -eu

XTERM_VERSION=6.0.0
XTERM_SHA256=908e66e04af6c8dc6b00dd3b54de088e2e81e5ed866284fd6c2fb3c2d1c7a3f6
PROGRAMS="blocks ants maze derelict life calc atmel gpio hello"
RISCV_PROGRAMS="hello calc"

cd "$(dirname "$0")"
SIMAVR=${SIMAVR:-$PWD/../../simavr/simavr}
FIRMWARE=../interpreter/obj/main.elf
mkdir -p build/include

# Only the core of the AT90S1200. These two files replace the generated files of simavr.
cat > build/include/sim_core_config.h <<END
#pragma once
#define CONFIG_SIMAVR_VERSION "demo"
#define CONFIG_AT90S1200 1
END
cat > build/include/sim_core_decl.h <<END
#pragma once
#include "sim_core_config.h"
extern avr_kind_t at90s1200;
#ifdef AVR_KIND_DECL
avr_kind_t *avr_kind[] = {&at90s1200, NULL};
#endif
END

rm -rf dist
cp -r www dist

# Emulator
fetch=0x$(avr-nm "$FIRMWARE" | sed -n 's/ . fetch$//p')
sources=$(find "$SIMAVR/sim" -name 'sim_*.c' -o -name 'avr_*.c')
"${EMCC:-emcc}" -O3 -flto -Wno-everything -DFETCH="$fetch" \
  -Ibuild/include -I"$SIMAVR/sim" -I"$SIMAVR/sim/avr" -I"$SIMAVR/cores" -I../simulator/models \
  $sources "$SIMAVR/cores/sim_at90s1200.c" ../simulator/models/*.c src/demo.c \
  -sMODULARIZE -sEXPORT_ES6 -sENVIRONMENT=worker,node -sFILESYSTEM=0 -sEXPORTED_RUNTIME_METHODS=HEAPU8 \
  -o dist/emulator.js

avr-objcopy -O binary "$FIRMWARE" dist/firmware.bin
mkdir dist/programs
for program in $PROGRAMS; do cp "../sdk/obj/$program.bin" dist/programs/; done
for program in $RISCV_PROGRAMS; do cp "../riscv-emulator/obj/$program.bin" "dist/programs/riscv-$program.bin"; done

# Terminal
archive=build/xterm-$XTERM_VERSION.tgz
[ -f "$archive" ] || curl -fsSL -o "$archive" "https://registry.npmjs.org/@xterm/xterm/-/xterm-$XTERM_VERSION.tgz"
echo "$XTERM_SHA256  $archive" | sha256sum -c -
tar xzf "$archive" -C build
cp build/package/lib/xterm.mjs build/package/css/xterm.css dist/
sed -i '/^\/\/# sourceMappingURL=/d' dist/xterm.mjs

mkdir dist/licenses
cp "$SIMAVR/../COPYING" dist/licenses/simavr.txt
cp build/package/LICENSE dist/licenses/xterm.txt
cp ../LICENSE dist/licenses/miercomputer.txt

echo "Done. Start the demo with: python3 -m http.server -d demo/dist"
