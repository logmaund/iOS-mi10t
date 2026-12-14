#!/bin/bash
# Static inspection only. Compare macOS output, whose SDK is installed on this Mac.
set -euo pipefail
src=$(cd "$(dirname "$0")" && pwd)
d="$src/../../usb-log"
lab="$1"
sdk=$(/usr/bin/xcrun --sdk macosx --show-sdk-path)
for arch in arm64 arm64e; do
    dest="$lab/storage-lab/chains/abi/mac-$arch"
    mkdir -p "$dest"
    (
        cd "$dest"
        cc=(/usr/bin/clang -target "$arch-apple-macos14.0" -isysroot "$sdk" -O2 -ffreestanding -fno-stack-protector -fno-builtin)
        ld=(/usr/bin/ld -arch "$arch" -platform_version macos 14.0 14.0 -syslibroot "$sdk" -fixup_chains)
        "${cc[@]}" -DBOLT_BIAS=2 -c "$d/dynamic/calc.c" -o calc.o
        "${cc[@]}" -DSTAGE_BONUS=7 -c "$d/multi/stage.c" -o stage.o
        "${cc[@]}" -c "$src/app.c" -o app.o
        "${ld[@]}" -dylib -install_name @loader_path/libBolt.dylib calc.o -lSystem -o libBolt.dylib
        "${ld[@]}" -dylib -install_name @loader_path/libStage.dylib stage.o libBolt.dylib -lSystem -o libStage.dylib
        "${ld[@]}" app.o libBolt.dylib libStage.dylib -lSystem -o app
        chmod 600 app *.dylib
        /usr/bin/dyld_info -fixups app libStage.dylib > fixups.txt
        "$lab/bin/llvm-objdump" --macho --chained-fixups app libStage.dylib > metadata.txt
        echo "$arch"
        grep 'pointer_format' metadata.txt
        cat fixups.txt
    )
done
arm="$lab/storage-lab/chains/abi/mac-arm64"
auth="$lab/storage-lab/chains/abi/mac-arm64e"
test "$(grep -c 'pointer_format = 6 ' "$arm/metadata.txt")" -eq 2
test "$(grep -c 'pointer_format = 12 ' "$auth/metadata.txt")" -eq 2
test "$(grep -c ' bind ' "$arm/fixups.txt")" -eq 3
test "$(grep -c ' rebase ' "$arm/fixups.txt")" -eq 1
test "$(grep -c ' auth-bind ' "$auth/fixups.txt")" -eq 3
test "$(grep -c ' auth-rebase ' "$auth/fixups.txt")" -eq 1
echo "PASS macOS metadata only"
