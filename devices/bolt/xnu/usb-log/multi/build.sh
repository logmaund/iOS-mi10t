# Continue the Test 08 builder with the same compiler and library ABI.
M="$HERE/tools/multi"
for bonus in 7 9; do
    "${cc[@]}" -DSTAGE_BONUS=$bonus -c "$M/stage.c" -o "$W/stage.o"
    "${ld[@]}" -dylib -install_name /usr/lib/libStage.dylib "$W/stage.o" \
        "$HERE/libBolt2.dylib" -o "$HERE/libStage$bonus.dylib"
done
"${cc[@]}" -c "$M/chain.c" -o "$W/chain.o"
"${cc[@]}" -DTRANSITIVE_ONLY -c "$M/chain.c" -o "$W/indirect.o"
"${ld[@]}" -o "$HERE/bolt-chain" "$W/chain.o" "$HERE/libStage7.dylib" "$HERE/libBolt2.dylib"
"${ld[@]}" -o "$HERE/bolt-indirect" "$W/indirect.o" "$HERE/libStage7.dylib"
cp "$HERE/bolt-chain" "$HERE/bolt-indirect" "$W/root/bin/"
chmod 755 "$W/root/bin/bolt-chain" "$W/root/bin/bolt-indirect"
cp "$HERE/libStage${STAGE_BONUS:-7}.dylib" "$W/root/usr/lib/libStage.dylib"
for target in bolt-chain bolt-indirect libStage7.dylib; do
    "$L/llvm-objdump" --macho --bind --dylibs-used --exports-trie "$HERE/$target"
done
