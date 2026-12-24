#!/bin/sh
set -e
ld=$1
sed -i -e 's/:ALIGN/: ALIGN/g' -e 's/ SUBALIGN(4)//' "$ld"
sed -i -E 's/^([[:space:]]*[.][A-Za-z0-9_.]+)[[:space:]]+ALIGN[(]([0-9a-fA-Fx]+)[)][[:space:]]*:/\1 : ALIGN(\2)/' "$ld"
python3 "$(dirname "$0")/merge_sections.py" "$ld" "$ld" > /dev/null
sed -i -E '/^ *__(adddf3|divdi3|fixdfsi|udivmoddi4) = ABSOLUTE/d' "$ld"
awk '!done && /^ *\*\(\.text\)$/ {print "  *(.text) *libc_*.o(.text.*) *libm_*.o(.text.*) *builtins-*.o(.text.*)"; done=1; next} {print}' "$ld" > "$ld.tmp" && mv "$ld.tmp" "$ld"
grep -q "libc_\*" "$ld"

sed -i 's/ \*(\.cpu1_stack)/ KEEP(*(.cpu1_stack))/' "$ld"
grep -q 'KEEP(\*(.cpu1_stack))' "$ld"
