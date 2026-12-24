#!/bin/sh
# Builds badge programs: PI32V2=/path/to/pi32v2-llvm/bin sh programs/build.sh paint xmas/globe
set -e
cd "$(dirname "$0")"
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
sed 's|#include "generic/typedef.h"|typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;|' ../firmware/src/badge.h > "$T/badge.h"
cp fun.h xmas/xmas.h "$T/"
for p in "$@"; do
    cp "$p.c" "$T/p.c"
    "$PI32V2/clang" --target=pi32v2 -Os -ffreestanding -Wall -Wno-unused-function -I"$T" -c "$T/p.c" -o "$T/p.o"
    "$PI32V2/ld.lld" -T prog.ld -e entry "$T/p.o" -o "$T/p.elf"
    "$PI32V2/llvm-objcopy" -O binary "$T/p.elf" "$T/p.bin"
    end=$("$PI32V2/llvm-nm" "$T/p.elf" | grep ' prog_end$' | cut -d' ' -f1)
    python3 - "$T/p.bin" "$end" "$p.bin" <<'P'
import sys
data, size = open(sys.argv[1], "rb").read(), int(sys.argv[2], 16) - 0x192000
assert len(data) <= size <= 48 * 1024
open(sys.argv[3], "wb").write(data.ljust(size, b"\0"))
print(sys.argv[3], size, "bytes")
P
done
