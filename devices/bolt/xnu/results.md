# December 13, 2026

| Test | Observed result |
| --- | --- |
| Apple source pin | Verified ac9718fb1af618d5ce8678d0dc6e8a58f252216f during assembly |
| ARM64 build | Linked a development kernel with both Bolt and QEMU board entries |
| Standalone USB | A virtual USB drive booted through EDK2 without preloading the payload into guest memory |
| Compressed USB | The QEMU entry reached Darwin Kernel Version 12377.121.6, APFS root and a shell. Uptime and ps responded. The process list showed PID 0 kernel_task and PID 1 launchd, the HakiOS test program. A paging thread reported a processor affinity warning. |
| Board refusal | The Bolt entry stopped on the virtual display and timer mismatch for both packaging variants |
| ESP32 reconstruction | Read back all sectors through the compiled host copy of the USB read logic. They matched the source image. QEMU loaded this disk read-only and stopped at the Bolt hardware check. |

Local evidence in `~/.local/share/bolt-xnu` includes packed-boot.log, packed-usb.png, readback-boot.log, esp-build.log and test-packed.log.

## SHA-256

~~~
700d9089604f625fb5c9c9b49354227e33e681ebaa948e8fc2750fcdf0564803  bolt.macho
e99bf2ae476a038a1d9a4f7cdaec40172d3cf9b409ca808590fd23b700b50e82  root.img
a42e9d28e2b1a0128a32aa39c1b529fcaa7e15c3b384e2d447ef7db40317cca6  standalone/qemu/EFI/BOOT/BOOTAA64.EFI
00f9cd195a886881ec06d2b1425e6693b14972bec11d0afb621d34e17312f230  standalone/bolt/EFI/BOOT/BOOTAA64.EFI
ccac52edc075b0bff9e505e0c251e2855146e3c24155c58c69d1e656d51b8c4c  packed/qemu/EFI/BOOT/BOOTAA64.EFI
01572db0508415f194d5ee8ddbf51eb15b58a24120f7e7bfbc132ec00c02e8b2  packed/bolt/EFI/BOOT/BOOTAA64.EFI
7db3078be43b8418835d43880b67d0e7d4e99a6c59fb4b4909bc555d54859ac6  esp/bolt.img
3a626c79dfd453a04ddc68e7677a94104da331057500f1a2a66bdc4f8b36f21b  esp/.pio/build/observe/partitions.bin
15adbad3b421344624e0103c9acaa418631943bcce304d57ba1c00d68383ee66  esp/.pio/build/observe/firmware.bin
~~~

## ESP32 installation

The full rollback file and its checksum are in the private build directory. The partition table at 0x8000 and application at 0x10000 passed separate digest verification after upload. ESP32 boot 114 reported BOOT_ENTER enabled, USB started and history saved. The previous read-only Test 05 drive is replaced. The ESP32 boot count is independent of the phone.

The former Wii U UDisk disappeared during both attempts to create a partition map. No usable volume or boot files on it were confirmed. Treat its old contents as potentially changed.

## Native Razer result

**PASS on the Razer Phone 2, photographed December 13, 2026.** After selecting the ESP32 disk in Simple Init, the operator photographed the device showing the APFS root, the HakiOS test program running as `/sbin/launchd` with PID 1, the shell banner and a `#` prompt.

| Visible on the phone | Interpretation |
| --- | --- |
| `bolt (Razer Phone 2 (Renegade linus 2301.1))` | The [test program](https://github.com/oosexgang/hakios-xnu-kernel/blob/f6255b626910bede2f147b91f763af359119fd9f/tools/qemu-init/main.c) reads the board name and description from the running kernel. The QEMU test reports `qemu-virt`. |
| Darwin Kernel Version 12377.121.6, arm64 | The photographed build timestamp matches the local kernel build. |
| One processor, 1535 MB | The loader caps the memory window at 1536 MiB and reserves 1 MiB for panic logs. This is the kernel allocation. |
| Swap file creation failed | Boot continued through PID 1 to the prompt. The cause and behavior under memory pressure are untested. |

The original photograph is stored outside Git at `~/.local/share/bolt-xnu/known-good/bolt-01/razer-shell.jpg`. Its SHA-256 is `bdedcba1a82aabc9aa9139f9df53712635f14bca71b3c2976a12f16ddd5e6023`. Run `shasum -a 256 -c photo.sha256` there to verify the copy.

The photo establishes shell startup. The Mac was disconnected and no phone serial transcript was collected. Only QEMU ran `uptime` and `ps`. Physical shell input, repeatability, internal storage, other CPU cores and iOS userspace remain unverified. BOOT was tested as Enter in UEFI.

The verified local application, partition table, EFI image and checksums are preserved under `~/.local/share/bolt-xnu/known-good/bolt-01`. Keep the [next Wi-Fi test](next-test.md) separate from this baseline.

## Wireless bench firmware, December 13, 2026

The [wireless staging test](wireless/README.md) reuses the photographed Razer XNU disk. The sender pins the whole FAT volume and EFI hashes. No iOS system image or debugger is included.

The Mac loopback test sent 5,366,784 bytes through the shared receiver. Blank flash and recovery from corruption required 1,312 sector erases in the model. An identical transfer used zero staging erases. All three reconstructed disks matched the original 16 MiB image byte for byte. A wrong key, replay, malformed signature, oversize and corrupted duplicate left the previous disk intact. Incomplete and corrupted replacements left no mountable disk. An unpaired peer received only a fresh challenge. QEMU loaded the USB EFI and the loader declined the non-Razer machine as expected. The host Enter button regression suite passed.

The COM preflight matched the original partition table and XNU app against the rollback copies. After the wired update the ESP32 verified the 3,072-byte table, 770,592-byte application and 5,370,880-byte signed disk region independently. Boot 118 reported Enter enabled, 5,366,784 payload bytes, USB stack started, history saved and the radio off. These checks establish offline startup on the ESP32. The phone was disconnected during installation.

**PASS on physical ESP32 Wi-Fi.** The first window expired without a connection. The Mac detected the exact access point intermittently. The user reported a possible password error. The stored Wi-Fi details matched the firmware. On the second staging window the Swift interpreter joined the paired access point and the Mac received a verified receipt. Total time for the transfer and verification was 11.1 seconds. The Mac subsequently left the staging subnet and had a default route over Wi-Fi.

```text
PASS 5366784 bytes compared and verified on receiver
STAGE verified=1
BOOT_ENTER enabled=1
BOLT ready=1 bytes=5366784 radio=0 saved=1
```

The transfer used the duplicate disk path, so the board compared the full data stream with flash. A different image has only been written through the host simulation and the initial wired install. No new boot on the Razer was attempted during this bench test. The local session log is in `~/.local/share/bolt-xnu/wireless/bench-retry.log`.

[Internal Razer boot experiment](internal/README.md) covers the later boot_b build, the standalone menu path and recovery notes.

## Standalone boot from boot_b

**PASS by operator report, December 13, 2026.** The first boot entered the UEFI Shell after the timeout. On the next attempt with no ESP32 the Razer reached the Darwin banner and a `#` prompt from the internal menu. The root disk remains in RAM. Console input and post-handoff communication to the ESP32 remain unverified. See [the internal boot record](internal/README.md).

[Optional direct USB log test](usb-log/README.md) records the later diagnostic build and its separate host and hardware results.

## Direct USB across early XNU startup

On December 13 the Razer returned from XNU checkpoint 21 to UEFI and the Mac verified both fixed USB messages. The separate 15-second log transfer timed out. The [Test 03 record](usb-log/README.md#physical-result-for-test-03) separates those results and identifies the local captures.
