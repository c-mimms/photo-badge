set -e
HERE=$(cd "$(dirname "$0")" && pwd)
A=/work/sdk/cpu/br28/liba/cpu.a; O=/work/tc/bin
[ -f /work/cpu.a.orig ] || cp $A /work/cpu.a.orig
cp /work/cpu.a.orig $A
M=$($O/llvm-ar t $A | grep startup.S.o); echo "members: $M"
rm -rf /tmp/sf; mkdir /tmp/sf; cd /tmp/sf
$O/llvm-ar x $A $M
python3 -I "$HERE/allocfix.py" $(ls)
$O/llvm-ar r $A $(ls)
$O/llvm-ar t $A | wc -l; $O/llvm-ar t /work/cpu.a.orig | wc -l
