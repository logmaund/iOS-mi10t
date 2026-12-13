# Sourced only while generating the private, disposable APFS test image.
mkdir -p "$W/root/usr/lib"
D="$HERE/tools/dynamic"
cc=("$L/clang" -target arm64-apple-ios16.5 -O2 -ffreestanding -fno-stack-protector -fno-builtin -Wall -Wextra -Werror -I"$HERE/tools/qemu-init")
ld=("$L/ld64.lld" -arch arm64 -platform_version 2 16.5 16.5 -no_adhoc_codesign -no_fixup_chains)
for unit in consumer linker; do
    "${cc[@]}" -c "$D/$unit.c" -o "$W/$unit.o"
done
"${ld[@]}" -pagezero_size 0 -headerpad 400 -e _start "$W/linker.o" -o "$W/linker.lld"
python3 "$HERE/kernel/host/llvm/place-kernel.py" --program "$W/linker.lld" "$W/dyld.static"
python3 "$D/format.py" "$W/dyld.static" "$W/root/usr/lib/dyld"
for bias in 2 4; do
    "${cc[@]}" -DBOLT_BIAS=$bias -c "$D/calc.c" -o "$W/calc.o"
    "${ld[@]}" -dylib -install_name /usr/lib/libBolt.dylib "$W/calc.o" -o "$HERE/libBolt$bias.dylib"
done
"${ld[@]}" -o "$W/root/bin/bolt-dynamic" "$W/consumer.o" "$HERE/libBolt2.dylib"
cp "$HERE/libBolt${BOLT_BIAS:-2}.dylib" "$W/root/usr/lib/libBolt.dylib"
chmod 755 "$W/root/usr/lib/dyld" "$W/root/bin/bolt-dynamic"
cp "$W/root/usr/lib/dyld" "$W/root/bin/bolt-dynamic" "$HERE/"
"$L/llvm-objdump" --macho --bind --dylibs-used "$HERE/bolt-dynamic"
"$L/llvm-objdump" --macho --exports-trie "$W/root/usr/lib/libBolt.dylib"
