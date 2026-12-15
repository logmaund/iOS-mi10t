#!/bin/bash
# Build only the project's ARM64 fixtures in an empty staging directory.
set -eu
umask 077
tools="$1/bin"
out="$2"
mkdir "$out"
cc=("$tools/clang" -target arm64-apple-ios16.5 -O2 -ffreestanding -Wall -Wextra -Werror)
ld=("$tools/ld64.lld" -arch arm64 -platform_version ios 16.5 16.5 -adhoc_codesign -no_fixup_chains)
for bias in 5 11; do
    "${cc[@]}" -DADJUSTMENT=$bias -c provider.c -o "$out/value$bias.o"
    "${ld[@]}" -dylib -install_name /usr/lib/libBolt.dylib "$out/value$bias.o" -o "$out/value$bias.dylib"
done
"${cc[@]}" -DADJUSTMENT=7 -DUNRELATED -c provider.c -o "$out/other.o"
"${ld[@]}" -dylib -install_name /usr/lib/libBolt.dylib "$out/other.o" -o "$out/other.dylib"
"${ld[@]}" -dylib -install_name /usr/lib/libStage.dylib "$out/value5.o" -o "$out/stage.dylib"
"${cc[@]}" -c client.c -o "$out/client.o"
"${cc[@]}" -DUNRELATED -c client.c -o "$out/unrelated.o"
"${ld[@]}" "$out/client.o" "$out/value5.dylib" -o "$out/client"
"${ld[@]}" "$out/unrelated.o" "$out/other.dylib" -o "$out/unrelated"
"${ld[@]}" "$out/client.o" "$out/stage.dylib" -o "$out/staged"
for file in "$out"/*.dylib "$out/client" "$out/unrelated" "$out/staged"; do
    /usr/bin/codesign --verify --strict --verbose=2 "$file"
done
"${cc[@]}" -c wrong_kind.c -o "$out/wrong_kind.o"
"${ld[@]}" "$out/wrong_kind.o" -o "$out/wrong_kind"
/usr/bin/codesign --verify --strict --verbose=2 "$out/wrong_kind"
