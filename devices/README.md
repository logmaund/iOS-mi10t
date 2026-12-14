# Mi 10T development with a Razer test device

Apollo is the target. While the Mi 10T is locked, use the Razer to check shared boot and display code. Move hardware testing to the Mi 10T after unlock and a board comparison.

## Reproduce on the Mac

Use Python 3.12 or newer, Clang with sanitizers and dtc. Run from the fork root.

```sh
python3 -B tools/check.py
python3 -B tools/check.py bolt
python3 -B tools/check.py both
```

The default and the explicit `both` option check both profiles. The second command isolates the Razer host fixture. Use the [paired QEMU runner](paired-qemu.md) for emulator tests. All three are offline. The runner checks the archive digest, extracts it under .local on first use and verifies 3,102 source files. Keep this reference copy unchanged. The Git history contains the archive, profiles and test tools. It excludes the generated working copy. No command here needs a phone.

## What each profile means

| Item | [Apollo](apollo/profile.toml) | [Bolt](bolt/profile.toml) |
| --- | --- | --- |
| Role | Xiaomi Mi 10T, primary | Razer Phone 2, shared-code tests |
| Source | Archived UniXNU-apollo-ios27 board plus UniXNU-sm8250-common | [Razer vendor tree comparison](bolt/bolt.json) and [measured GOP](bolt/razer-native.json) |
| Memory | Collaborator's 6 GiB reference with 4 GiB requested | Synthetic 128 MiB host fixture, never a physical RAM map |
| Display | 1080 × 2400, mock padded stride | 1440 × 2560, measured 5760-byte rows |
| Local hardware | Pending unlock and comparison | EFI inventory, RAM allocation, [Test 03 and UEFI return](bolt/razer-handoff03.json), [Test 04 pass](bolt/test04/results.json), [photographed native XNU shell](bolt/xnu/results.md) |

The earlier top-level dts/apollo.dts predates the 6 GiB changes. The runner uses the board and device tree inside the [collaborator snapshot](../docs/apollo-source-backup.md). It compiles both trees with dtc, runs UniXNU's generator and independently decodes the resulting Apple device trees. The Apollo test supplies a temporary placeholder identifier. The Bolt fixture omits all Apollo-specific device drivers, firmware, storage settings and OS identity. Neither test emits a boot image.

## What transferred

The CPU affinity values, 19.2 MHz timebase, PSCI method and GIC ranges agree across the inputs. Their ADT encodings are checked independently for each profile. Both go through the exported DarwinBoot BootVideo.h using a small host protocol shim. A valid framebuffer must produce the expected six fields. Short storage, short stride and an unsupported pixel format must fail. The Bolt test replays previously measured values on the Mac. It does not invoke the phone's GPU.

The earlier Razer Test 03 used a HakiOS-style 736-byte argument structure. The exported UniXNU DarwinBoot header uses 1,152 bytes. Both place CommandLine at 108, but the field grows from 608 to 1,024 bytes. BootFlags and MemorySizeActual move to offsets 1,136 and 1,144. The host check compiles those assertions for ARM64. The generator also names the interrupt controller /arm-io/intc and encodes timebase-frequency in four bytes. Test 03 used /arm-io/gic and eight bytes. Do not reuse its serialized arguments or tree as a UniXNU handoff. Verify the final kernel headers separately.

## Evidence and next steps

The [collaborator report](../docs/apollo-progress-2026-12-13.md) describes a readable Setup Assistant with intermittent stalls on their handset. Only host tests ran here for Apollo. The original display fallback, fence wait and render-server recovery checks passed. The original touch test ran with synthetic section data through mock SPI. This does not validate the physical controller, firmware or HID linkage.

1. The Razer passed the UniXNU boot data rehearsal. Use its measured GOP geometry for display regression tests. Keep Apollo-specific GPU and touchscreen tests on the Mi 10T.
2. After unlocking the Mi 10T, compare its live DRAM banks and reserved areas, display, touch controller and storage layout to the archived board. In particular the board embeds handset-specific storage offsets. Do not assume the local MIUI layout matches. Keep the Razer firmware, boot slots and touch configuration separate.
3. Confirm the missing UEFI checkout, kernel and separate OS and firmware inputs before preparing a temporary Apollo build. Measure first readable screen, continued animation and first input separately. Storage, GPU, input, audio, networking and power remain unverified on the local Mi 10T.

## Source revisions

- Ehgemus/darwin-apollo base fbdcbe21d3a3d5e217fa182f0290864971d0cfa0
- Exported UniXNU head 7d85ede80092050f4d87f72ac7229bb605ce07fb
- Exported UniXNU-apollo-ios27 head 0d2b5e18007c6d02d3e209f66c50e8f1aa927269
- Target profile ios-27.0.1-24A446, XNU 12377.121.6. These pins describe the UniXNU tests. The later HakiOS kernel build is separate.
- The archive also contains local edits. Its file hashes take precedence over the heads when reproducing these tests.

## Test 04 · Bolt

The Razer operator reported **PASS** for the [UniXNU data rehearsal](bolt/test04/README.md). See the [collaborator summary](bolt/test04/hardware.md) and [results with build hashes](bolt/test04/results.json). Test 04 stopped before kernel entry.

## Test 05 · shared display checks

[Display recovery results and replay instructions](shared/test05/README.md) cover both phone geometries, the simulated failure and recovery sequence, and a visible Bolt EFI diagnostic. The result file reads are supporting evidence only.

The Razer reached five green bars. The saved ESP32 result agreed with the panel observation. See the [physical Test 05 result](shared/test05/results.json). Apollo hardware remains untested locally.

[ESP32 menu controls](../bridge/README.md) include a local Enter button for the read-only Test 05 disk and the earlier Bluetooth build.

## XNU RAM boot · Bolt

[Single-core XNU and APFS test](bolt/xnu/README.md) uses HakiOS as a separate kernel experiment. The Razer photo shows the Bolt board name, PID 1 and the shell prompt. [The run log](bolt/xnu/results.md) distinguishes this result from commands tested under QEMU.
