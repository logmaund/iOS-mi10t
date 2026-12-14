# Link our test app to the small static C archive. Keep the Test 09 dyld unchanged.
R="$HERE/tools/runtime"
for unit in start bolt probe; do
    "${cc[@]}" -std=c11 -c "$R/$unit.c" -o "$W/$unit.o"
done
"$L/llvm-ar" rcsD "$W/libBoltC.a" "$W/bolt.o"
"${ld[@]}" -e _start -o "$W/probe.lld" "$W/start.o" "$W/probe.o" "$W/libBoltC.a"
python3 "$HERE/kernel/host/llvm/place-kernel.py" --program "$W/probe.lld" "$W/root/bin/bolt-c" >/dev/null
chmod 755 "$W/root/bin/bolt-c"
cp "$W/libBoltC.a" "$W/root/bin/bolt-c" "$HERE/"
cp "$HERE/ios-target" "$W/root/etc/ios-target"
