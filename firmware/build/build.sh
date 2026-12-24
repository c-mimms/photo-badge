#!/bin/bash
cd /work/sdk; ulimit -n 8192
rm -f cpu/br28/tools/sdk.elf
make -j8 -k > /work/build.log 2>&1
E=cpu/br28/tools/sdk.elf; ls -la $E || { grep -m20 'error' /work/build.log; exit 1; }
O=/work/tc/bin; mkdir -p /work/out; rm -f /work/out/*
for s in text data moveable_slot data_code overlay_aec overlay_aac ps_ram_data_code; do $O/llvm-objcopy -O binary -j .$s $E /work/out/$s.bin 2>/dev/null; [ -f /work/out/$s.bin ] || : > /work/out/$s.bin; done
cd /work/out; cat text.bin data.bin moveable_slot.bin data_code.bin overlay_aec.bin overlay_aac.bin ps_ram_data_code.bin > app.bin
$O/llvm-objdump -d --no-show-raw-insn /work/sdk/$E > sdk.dis; $O/llvm-nm -n /work/sdk/$E > sym
ls -la; md5sum app.bin
