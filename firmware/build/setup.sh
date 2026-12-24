#!/bin/sh
set -e
apk add -q make bash python3 git file xz
cd /work/isa/pi32v2-isa
rm -rf /opt/jieli
sh tools/dropin/make_dropin.sh /work/tc/bin /work/rt /opt/jieli
D=/opt/jieli/common/lib/pi32v2-dropin
rm -rf $D.real; cp -rL $D $D.real; rm -rf $D; mv $D.real $D
W=$D/jlwrap.py
grep -q '"-fdiscrete-bitfield-abi"' $W || sed -i 's/        elif a == "-fno-allow-pointer-null":/        elif a == "-fdiscrete-bitfield-abi":\n            pass\n        elif a == "-fno-allow-pointer-null":/' $W
grep -q '"warn-stack-size"' $W || sed -i 's/^    "pi32v2-always-use-itblock",/    "warn-stack-size",\n    "pi32v2-always-use-itblock",/' $W
grep -n 'discrete\|warn-stack' $W
cp -r /work/libc/include/. /opt/jieli/pi32v2/include/
cp /work/libc/lib/libc.a /work/libc/lib/libm.a /opt/jieli/pi32v2/lib/r3-large/
grep -q 'stdint.h' /opt/jieli/pi32v2/include/string.h || sed -i '1i #include <stdint.h>' /opt/jieli/pi32v2/include/string.h
echo SETUPOK
