# Razer USB Test 09

This test extends [Test 08](test08.md) to a shared dependency and a dependency loaded indirectly. The kernel, original `bolt-dynamic` program and `libBolt` library are identical to their Test 08 counterparts. The new [linker](multi/linker.c) follows the load commands recursively, resolves imports by library ordinal and symbol name, and reuses a completed mapping within the same process. Only the library text is executable and only its data is writable.

## Three programs

* [bolt-dynamic](dynamic/consumer.c) calls `libBolt` directly. Three times 23 plus two gives 71.
* [bolt-chain](multi/chain.c) imports both libraries. [libStage](multi/stage.c) also imports `libBolt` and checks that the function address matches the one supplied by the program. A mismatch returns 120. The direct call returns 71 and the call through `libStage` adds 24, giving 95.
* [bolt-indirect](multi/chain.c) imports only `libStage`. Its result of 42 depends on the linker finding `libBolt` through the library's own dependency list.

This experimental linker accepts two known library paths, one regular function export per library, adjacent pointer imports, and the specific ARM64 layouts built here. It lacks general symbol resolution, chained fixups, the Apple shared cache and system frameworks. No Apple dyld or iOS apps are included.

## QEMU controls

[The comparison](multi/compare.py) verifies that each APFS image contains the same three programs, PID 1 and linker. It checks which libraries are present before booting each image. Exit 111 means a required library could not be opened.

| Library configuration | Original | Both imports | Indirect only |
|---|---:|---:|---:|
| Phone configuration | 71 | 95 | 42 |
| libBolt adds 4 instead of 2 | 73 | 99 | 44 |
| libStage adds 9 instead of 7 | 71 | 97 | 44 |
| libStage omitted | 71 | 111 | 111 |
| libBolt omitted | 111 | 111 | 111 |

The diagnostic and ordinary shell passed in QEMU. The phone loader rejected the virtual hardware as expected. The Mac rejected a Test 08 capture, wrong exit codes, missing program names and repeated child IDs. The image passed independent extraction and corruption checks.

## Reproduce locally

Run in this directory on the build Mac with the [Test 08 setup](test08.md#reproduce-locally). No phone is needed for these checks.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
out="$lab/usb-log09"
py="$lab/.venv/bin/python"
"$py" -B autotest.py "$lab" --multi
"$py" -B multi/compare.py "$lab"
"$py" -B make.py "$lab" --multi
clang -std=c11 -idirafter "$out" -DBOLT_MULTI -DBOLT_DYNAMIC -DBOLT_ALIGNED -DBOLT_TIMER -DPID1_DIAG check_events.c -o "$out/check_events"
"$out/check_events"
"$py" -B check_client.py --multi
"$py" -B checkpoint.py "$lab" --multi
"$py" -B package_log.py "$lab" --multi
```

For an installed Test 09, run `"$py" -B capture.py --multi` on the trusted Mac and keep the direct cable connected. Choose **UEFI Boot Menu → Darwin XNU**. Tap either volume key one second into the yellow prompt for the checks. The test requests a CPU halt after the last check, sends POST and schedules one restart. Leave the keys alone for eight seconds at the prompt for the ordinary shell instead. Keep raw logs private.

## Verified on the Razer Phone 2

On December 13, 2026, Fastboot wrote the 11,900,928-byte image to boot_b and selected B. Its automatic read of super was unsupported. Android A remained marked bootable and successful. The boot image SHA-256 is `6f555176598f5e578c5284dffe3f86d7048bed6405dfe4f7fccd7bac6f97424d`.

The Mac verified PRE and a 23,325-byte POST, including 21,875 bytes of XNU and console output. The capture identifies board bolt and virtual timer INTID 19. The following three lines summarize the observed launches.

| Program | Child PID | Exit |
|---|---:|---:|
| `/bin/bolt-dynamic` | 4 | 71 |
| `/bin/bolt-chain` | 5 | 95 |
| `/bin/bolt-indirect` | 6 | 42 |

The previous checks also passed. The static child returned 53, fork preserved separate values, the pipe delivered seven bytes, Mach delivered 64 messages and two 50 ms timer events took 100 ms. The operator saw POST waiting and CPU halted. The Mac confirmed transfer completion. The recorded halt followed the final PID 1 marker. There was no kernel panic or process crash in this log. The NVRAM controller remains unavailable.

The private POST SHA-256 is `49cdc654dded24da0794d9897eeceb302a93402aea542fe79d56c8d405dbe167`. The local archive at `~/.local/share/bolt-xnu/known-good/usb-log-test09` includes verified image and capture hashes, source snapshots and QEMU controls. Test 08 remains separately archived.
