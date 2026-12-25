#!/bin/sh
# Downloads the compiler that the app runs on the phone, 58 MB, into extras/android/compiler.
set -e
cd "$(dirname "$0")"
name=pi32v2-llvm-23.1.8-5-linux-arm64
sum=6aa0e00dfd8956e13ea497daef60da6718ab66eeb7d1583a15d7a08e45a29c49
mkdir -p compiler
curl -fL -o compiler/$name.tar.xz https://github.com/jvitkauskas/pi32v2-llvm/releases/download/pi32v2-23.1.8-5/$name.tar.xz
echo "$sum  compiler/$name.tar.xz" | shasum -a 256 -c -
tar -xf compiler/$name.tar.xz -C compiler --strip-components 1
rm compiler/$name.tar.xz
