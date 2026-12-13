# Sourced from the private copy of the HakiOS root builder.
mkdir -p "$W/root/bin"
"$L/clang" -target arm64-apple-ios16.5 -O2 -ffreestanding -fno-builtin -fno-stack-protector \
    -I"$HERE/tools/qemu-init" -Wall -Wextra -c "$HERE/tools/child.c" -o "$W/child.o"
"$L/ld64.lld" -arch arm64 -platform_version 2 16.5 16.5 -e _start -no_adhoc_codesign -no_fixup_chains \
    -o "$W/child.lld" "$W/child.o"
python3 "$HERE/kernel/host/llvm/place-kernel.py" --program "$W/child.lld" "$W/root/bin/bolt-child" > /dev/null
chmod 755 "$W/root/bin/bolt-child"
