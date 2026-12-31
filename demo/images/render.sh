#!/bin/sh
# Render www/images/board.webp from the PCB. Needs KiCad and ImageMagick.
set -eu

cd "$(dirname "$0")"
BUILD=../build/images
SOCKET='(model "${KICAD10_3DMODEL_DIR}/Package_DIP.3dshapes/DIP-20_W7.62mm_Socket.step"'
CHIP='(model "${KICAD10_3DMODEL_DIR}/Package_DIP.3dshapes/DIP-20_W7.62mm.step" (offset (xyz 0 0 4.5)) (scale (xyz 1 1 1)) (rotate (xyz 0 0 0)))'

mkdir -p $BUILD
# A copy of the board with a chip in the socket
awk -v socket="$SOCKET" -v chip="$CHIP" 'index($0, socket) { print chip } { print }' \
  ../../hardware/miercomputer.kicad_pcb > $BUILD/board.kicad_pcb
for quality in basic high; do
  kicad-cli pcb render --side top --background transparent -w 1400 --height 1300 \
    --quality $quality -o $BUILD/$quality.png $BUILD/board.kicad_pcb
done
# The high quality has shadows next to the board. The basic quality gives the edge of the board.
magick $BUILD/high.png -crop "$(magick $BUILD/basic.png -format '%@' info:)" +repage -quality 88 ../www/images/board.webp
