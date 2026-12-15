#!/bin/bash
set -eu
umask 077
tools="$1/bin"
out="$2"
cc=("$tools/clang" -target arm64-apple-ios16.5 -O2 -ffreestanding -Wall -Wextra -Werror -Dsample_value=contract_transform)
ld=("$tools/ld64.lld" -arch arm64 -platform_version ios 16.5 16.5 -no_fixup_chains -adhoc_codesign)
lib=libWitnessContract.dylib
"${cc[@]}" -DADJUSTMENT=0 -c provider.c -o "$out/contract.o"
"${ld[@]}" -dylib -install_name "@rpath/$lib" "$out/contract.o" -o "$out/$lib"
"${cc[@]}" -c client.c -o "$out/consumer.o"
"${ld[@]}" "$out/consumer.o" "$out/$lib" -rpath @executable_path -o "$out/sibling"
"${ld[@]}" "$out/consumer.o" "$out/$lib" -o "$out/no_path"
"${ld[@]}" "$out/consumer.o" "$out/$lib" -rpath @executable_path/Frameworks -o "$out/other_path"
for file in "$out/$lib" "$out/sibling" "$out/no_path" "$out/other_path"; do
    /usr/bin/codesign --verify --strict --verbose=2 "$file"
done
