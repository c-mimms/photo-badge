# Third-party code

`recovery/mengli.py`, `firmware/enc.py` and `firmware/sfc.py` follow the scrambling code in
https://github.com/kagaimiq/jl-uboot-tool, which has this licence:

MIT License

Copyright (c) 2023 Andrey Grigoryev (kagaimiq)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

## Arduino core

In `extras/arduino/hardware/photobadge/br28/cores/badge`, the files `Print`, `Printable`, `Stream`, `WString`, `WCharacter`,
`WMath`, `binary.h` and `new` are unchanged copies from https://github.com/arduino/ArduinoCore-avr version 1.8.6.
They are under the GNU Lesser General Public License, version 2.1 or later: see `COPYING.LGPLv2.1` in that folder.
The other files in the folder are ours, under the MIT licence.

## picolibc

`extras/arduino/hardware/photobadge/br28/libc` holds the headers and a compiled copy of https://github.com/picolibc/picolibc
version 1.8.12, built for this chip with pi32v2-llvm and with debug details removed. The notices are in
`COPYING.picolibc` in that folder. Parts of that file cover test and build files that the library does not contain.

## pi32v2-llvm

This repository does not contain this compiler. `extras/android/get-compiler.sh` downloads it, and the Android build puts
`clang` and `lld` into the app. They come from https://github.com/jvitkauskas/pi32v2-llvm version 23.1.8-5, under the
Apache License 2.0 with LLVM exceptions. The app holds the licence text. The build changes both programs: eight Linux
system calls that Android does not allow in apps now answer "not supported". See `avoidForbiddenCalls` in
`extras/android/app/build.gradle.kts`.
