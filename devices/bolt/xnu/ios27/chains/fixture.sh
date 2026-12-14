#!/bin/bash
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
d="$src/../../usb-log"
cd "$1"
cc=("$2/clang" -target arm64-apple-ios16.5 -ffreestanding -fno-stack-protector -fno-builtin -Wall -Wextra -Werror -O2)
ld=("$2/ld64.lld" -arch arm64 -platform_version 2 16.5 16.5 -no_adhoc_codesign -fixup_chains)
for bias in 2 4; do
  "${cc[@]}" -DBOLT_BIAS=$bias -c "$d/dynamic/calc.c" -o calc.o
  "${ld[@]}" -dylib -install_name /usr/lib/libBolt.dylib calc.o -o "libBolt$bias.dylib"
done
cp libBolt2.dylib libBolt.dylib
for bonus in 7 9; do
  "${cc[@]}" -DSTAGE_BONUS=$bonus -c "$d/multi/stage.c" -o stage.o
  "${ld[@]}" -dylib -install_name /usr/lib/libStage.dylib stage.o -reexport_library libBolt.dylib -o "libStage$bonus.dylib"
done
"${cc[@]}" -c "$src/app.c" -o app.o
"${ld[@]}" -o relay app.o -L. -no_implicit_dylibs libStage7.dylib
"${ld[@]}" -o direct app.o -L. libStage7.dylib
"${ld[@]}" -dylib -install_name /usr/lib/libStage.dylib stage.o libBolt.dylib -o ordinary.dylib
"${cc[@]}" -I"$3/tools/qemu-init" -c "$src/loader.c" -o loader.o
"$2/ld64.lld" -arch arm64 -platform_version 2 16.5 16.5 -no_adhoc_codesign -no_fixup_chains \
    -pagezero_size 0 -headerpad 400 -e _start loader.o -o loader.lld
python3 "$3/kernel/host/llvm/place-kernel.py" --program loader.lld loader.static
python3 "$d/dynamic/format.py" loader.static dyld
chmod 755 dyld
