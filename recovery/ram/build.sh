#!/bin/sh
# Builds the RAM helpers: PI32V2=/path/to/pi32v2-llvm/bin sh recovery/ram/build.sh
set -e
cd "$(dirname "$0")"
for n in unlock pinr wdt mark; do
    opt=-Os
    [ $n = unlock ] && opt=-O2
    "$PI32V2/clang" --target=pi32v2 $opt -ffreestanding -c $n.c -o $n.o
    "$PI32V2/ld.lld" -T ram13.ld $n.o -o $n.elf
    "$PI32V2/llvm-objcopy" -O binary $n.elf $n.bin
    rm $n.o $n.elf
done
