#!/bin/sh
# Compiles every example for the badge, then runs it on the Mac with memory checks and saves pictures of its screen.
cd "$(dirname "$0")/../hardware/photobadge/br28" || exit 1
L=tools/pi32v2-llvm
T=$(mktemp -d) || exit 1
BADGE="--target=pi32v2 -mcpu=r3 -Os -g -ffunction-sections -fdata-sections -fno-strict-aliasing -nostdlibinc -isystemlibc/include -DARDUINO=10819 -Icores/badge -Ivariants/badge"
CPP="-std=gnu++17 -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit"
mkdir "$T/core"
for f in cores/badge/*.cpp; do $L/bin/clang++ -c $CPP $BADGE -w "$f" -o "$T/core/$(basename "$f").o" || exit 1; done
for f in cores/badge/*.S; do $L/bin/clang -c --target=pi32v2 -mcpu=r3 "$f" -o "$T/core/$(basename "$f").o" || exit 1; done
for f in libraries/PhotoBadge/examples/*/*.ino; do
    n=$(basename "$f" .ino); d=$T/$n; mkdir "$d"
    { echo '#include <Arduino.h>'; cat "$f"; } > "$d/sketch.cpp"
    $L/bin/clang++ -c $CPP $BADGE -Wall "$d/sketch.cpp" -o "$d/sketch.o" || exit 1
    $L/bin/ld.lld -T variants/badge/sketch.ld -e badge_entry -u badge_entry --gc-sections "$d/sketch.o" "$T"/core/*.o --start-group libc/lib/libc.a $L/lib/clang/23/lib/pi32v2/libclang_rt.builtins.a --end-group -o "$d/sketch.elf" || exit 1
    echo "== $n: $($L/bin/llvm-size "$d/sketch.elf" | awk 'NR==2 {print $4}') bytes"
    clang++ -std=gnu++17 -g -O1 -w -fsanitize=address,undefined -include ../../../test/host.h -Icores/badge -Ivariants/badge "$d/sketch.cpp" cores/badge/Screen.cpp cores/badge/Print.cpp cores/badge/Stream.cpp cores/badge/SerialUSB.cpp cores/badge/WString.cpp cores/badge/WMath.cpp ../../../test/host.cpp -o "$d/run" || exit 1
    "$d/run" "$d" "14:35
" 2>&1 | head -20
    ffmpeg -y -v error -i "$d/%d.ppm" -vf "scale=240:240,tile=6x1" -frames:v 1 "$d/all.png"
done
echo "Pictures: $T"
