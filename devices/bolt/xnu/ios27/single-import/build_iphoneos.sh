#!/bin/bash
# Only our two source files. Local signing for the paired QEMU lab.
set -eu
umask 077
export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
out="$1"
mkdir "$out"
sdk=$(xcrun --sdk iphoneos --show-sdk-path)
swift=$(xcrun --sdk iphoneos --find swiftc)
target=arm64-apple-ios16.5
cc=("$swift" -sdk "$sdk" -target "$target" -Onone)
printf '%s\n' "$swift" "$sdk" > "$out/toolchain.txt"
xcrun --sdk iphoneos --show-sdk-build-version >> "$out/toolchain.txt"
"${cc[@]}" -print-target-info > "$out/target.json"
"${cc[@]}" -enable-library-evolution -module-name WitnessContract -emit-library -emit-module \
    -emit-module-path "$out/WitnessContract.swiftmodule" -Xlinker -install_name \
    -Xlinker @rpath/libWitnessContract.dylib -o "$out/libWitnessContract.dylib" ../layout/WitnessContract.swift
"${cc[@]}" -I "$out" -L "$out" -lWitnessContract -Xlinker -rpath -Xlinker @executable_path \
    ../layout/WitnessClient.swift -o "$out/witness"
for name in libWitnessContract.dylib witness; do
    /usr/bin/codesign --sign - --identifier "local.paired.swift.$name" "$out/$name"
    /usr/bin/codesign --verify --strict --verbose=2 "$out/$name"
done
