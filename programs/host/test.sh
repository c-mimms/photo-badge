#!/bin/sh
# Runs programs on the Mac with a fake screen and memory checks: sh programs/host/test.sh eye sand
cd "$(dirname "$0")/.." || exit 1
T=/tmp/ps; mkdir -p $T; rm -f $T/*.ppm
sed 's|#include "generic/typedef.h"|typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;|' ../firmware/src/badge.h > $T/badge.h
cp fun.h xmas/xmas.h $T/
for f in "$@"; do
    p=$(basename "$f")
    cp "$f.c" $T/ && clang -g -O1 -fsanitize=address,undefined -Wall -Wno-unused-function -I$T -o "$T/$p" "$T/$p.c" host/screen.c || exit 1
    "$T/$p" "$p" 2>&1 | grep -v "text '" | head -12
    ffmpeg -y -v error -i "$T/${p}_%d.ppm" -vf "scale=240:240,tile=6x1" -frames:v 1 "$T/$p.png"
done
