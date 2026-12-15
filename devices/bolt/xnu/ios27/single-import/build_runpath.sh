#!/bin/bash
# Local QEMU ARM64 only. Package the project interpreter before signing.
set -eu
umask 077
lab="$1"
out="$2"
mkdir "$out"
tools="$lab/bin"
cc=("$tools/clang" -target arm64-apple-ios16.5 -O2 -ffreestanding -fno-builtin -Wall -Wextra -Werror)
ld=("$tools/ld64.lld" -arch arm64 -platform_version ios 16.5 16.5 -no_fixup_chains)
case ${3-} in
    constant) cc+=(-DBOLT_CONST_LAYOUT -I.) ;;
    chains) cc+=(-DBOLT_CONST_LAYOUT -DBOLT_OFFSET_CHAIN -I.) ;;
    '') ;;
    *) exit 2 ;;
esac
"${cc[@]}" -DBOLT_WITNESS_RPATH -I"$lab/hakios/tools/qemu-init" -c ../../usb-log/multi/linker.c -o "$out/linker.o"
"${ld[@]}" -pagezero_size 0 -headerpad 400 -e _start "$out/linker.o" -o "$out/linker.lld"
"$lab/.venv/bin/python" -B "$lab/hakios/kernel/host/llvm/place-kernel.py" --program "$out/linker.lld" "$out/loader.static"
"$lab/.venv/bin/python" -B ../../usb-log/dynamic/format.py "$out/loader.static" "$out/dyld"
chmod 700 "$out/dyld"
/usr/bin/codesign --sign - --identifier local.paired.import.loader "$out/dyld"
/usr/bin/codesign --verify --strict --verbose=2 "$out/dyld"
if [[ -z ${3-} ]]; then bash build_sibling.sh "$lab" "$out"; fi
