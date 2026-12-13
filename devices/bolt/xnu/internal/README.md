# Internal Razer XNU boot

This local experiment is specific to the Razer Phone 2 (Fastboot product `cheryl2`, Renegade target `linus`, XNU board `bolt`). The selected target is `boot_b`. Keep stock Android on A. Never use this image on the Mi 10T.

## What moved

The existing [Renegade 2301.1](https://github.com/edk2-porting/edk2-msm/tree/2301.1/Platform/Qualcomm/sdm845) boot image now carries an extra firmware volume application. The app is the exact ARM64 EFI from the photographed [USB boot](../results.md#native-razer-result). It includes the compressed XNU kernel, HakiOS test init and APFS RAM disk. Changes to that RAM disk disappear at reset. The ESP32 is not needed to supply the disk. There is no wireless write path to the phone.

The [boot manager](https://github.com/edk2-porting/edk2-msm/blob/2301.1/Platform/RenegadePkg/Library/PlatformBootManagerLib/PlatformBm.c) registers a fixed set of entries. This build points the UAS menu shortcut to the new application GUID and gives it the label **Darwin XNU - Razer RAM boot**. The original mass storage app, Simple Init, Shell, pre-PI firmware, board DTB and Android header parameters remain in place. All 82 existing inner file offsets are unchanged. Only the two boot menu constants in BdsDxe change within those files. The additional EFI grows the decompressed main firmware volume from 31,250,688 to 36,561,728 bytes. The outer firmware device is still 32 MiB.

To test the internal path leave the ESP32 disconnected, enter Simple Init and open UEFI Boot Menu. Choose **Darwin XNU - Razer RAM boot**. Look for the Darwin banner, the board name, PID 1 and the shell prompt. If the key stops working, identify the selected menu before trying Enter. The ESP32 also advertises a removable disk, so selecting its Espressif entry would invalidate a standalone test.

## Reproduction on the lab Mac

Run from this directory with the original image, the local lab and 7-Zip available. Neither script communicates with a phone. The builder pins both inputs. Keep firmware and keys out of the repository.

```sh
lab="$HOME/.local/share/bolt-xnu"
base="../../../../../razer/darwin/linus/boot-linus.img"
"$lab/.venv/bin/python" -B build.py "$lab" "$base"
"$lab/.venv/bin/python" -B check.py "$lab"
```

The verifier reopens the Android v1 image, validates its ID, data lengths, gzip and guided LZMA sections, FV sizes and checksums, firmware file headers, GUIDs, menu bindings, unchanged records and payload bytes. 7-Zip independently parsed the inner FV and extracted the same app. QEMU ran the extracted app and stopped at the expected board mismatch. The Qualcomm pre-PI and Android boot path cannot be established by that QEMU test.

## December 13, 2026 installation

| File under `~/.local/share/bolt-xnu/internal` | SHA-256 |
| --- | --- |
| `bolt-b.img` | `6b89dc5bc32866b79f880ec7d61168869dad94d848727e4f12f9dd5fc291d78f` |
| `renegade-original.img` | `2e563fd438689af2614670f0be208904a9294129fb090a53be9a2408a8282312` |
| `extracted.efi` | `01572db0508415f194d5ee8ddbf51eb15b58a24120f7e7bfbc132ec00c02e8b2` |

Wired Fastboot reported the unlocked Razer, a 64 MiB boot slot, battery check yes and 3823 mV. It reported success sending and writing 11,894,784 bytes to boot_b, selecting B and rebooting. An earlier automatic query for super was unsupported. No write targeted that partition. A remained successful and bootable. B had seven tries at selection and was not marked successful. [Android A/B fallback](https://source.android.com/docs/core/architecture/bootloader/updating) can eventually return the phone to A. There was no on-device partition readback. The private transcript is in `internal/install.log`.

If B fails, the recovery target is the confirmed stock slot A via Fastboot. The saved Renegade image restores the prior UEFI build on B if needed. It is not a copy of factory boot_b. Avoid changing A's contents, wiping the phone, or relocking with a custom image installed.

## Debugging

The verified [Wi-Fi stage](../wireless/README.md) handles boot media and a local Enter button. The [current platform description](../boards/bolt/soc.dtsi) maps the interrupt controller and the [board file](../boards/bolt/board.dts) enables no USB controller. UEFI USB activity ends at handoff. For a future one-way log channel, first prove one numbered message from the running kernel on a supported transport. Distinguish a loader message from a kernel message. Until that succeeds the ESP32 cannot observe a kernel panic. Keep the framebuffer and photographs as the diagnostic fallback.

In the two local stock hardware descriptions (`razer/darwin/trees/mp.dts` and `pvt.dts`), USB0 is a Qualcomm DWC3 wrapper with a Synopsys controller. The separate USB1 parent is disabled despite the host setting on its child. USB0 is the candidate to investigate. Neither a description in the stock tree nor USB enumeration under Renegade proves that XNU can use the block after exit from boot services. Do not assume its clocks, role, DMA buffers or interrupts survive the handoff. The first independent test should use a fixed, one-way log marker and keep the screen log active. No remote command input is needed.

The first internal startup reached the UEFI Shell automatically after the operator missed the Simple Init countdown. This confirms that the rebuilt firmware started. The Renegade boot manager binds the up scan code to Simple Init. Press Volume Up during the splash to catch that menu. The firmware shell is distinct from the Darwin test prompt.

**PASS on the physical Razer, December 13, 2026.** After retrying through Simple Init with the ESP32 disconnected, the operator reported the Darwin banner and a `#` prompt. This establishes standalone startup from B through the internal menu. There is no second photograph, input test or kernel serial capture from this run. The earlier photograph belongs to the USB run. The verified build, previous Renegade image, checksums and installation transcript are archived in `~/.local/share/bolt-xnu/known-good/bolt-02`.
