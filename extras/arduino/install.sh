#!/bin/sh
# Adds the Photo Badge board to the Arduino IDE:
#   sh extras/arduino/install.sh /path/to/pi32v2-llvm [SKETCHBOOK]
set -e
cd "$(dirname "$0")"
compiler=${1:?"give the folder of the unpacked compiler, the one that contains bin"}
book=${2:-$HOME/Documents/Arduino}
[ -x "$compiler/bin/clang" ] || { echo "no bin/clang in $compiler"; exit 1; }
compiler=$(cd "$compiler" && pwd)
board=$book/hardware/photobadge/br28
mkdir -p "$board"
rsync -a --delete --exclude tools/pi32v2-llvm --exclude __pycache__ hardware/photobadge/br28/ "$board/"
cp ../../tools/rwusb.py ../../tools/rwlib.py "$board/tools/"
ln -sfn "$compiler" "$board/tools/pi32v2-llvm"
echo "Installed in $board. Restart the Arduino IDE and choose the board Photo Badge."
