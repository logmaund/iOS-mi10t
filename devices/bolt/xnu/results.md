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

**PASS by operator observation on December 13, 2026.** The operator selected the ESP32 disk from Simple Init on the Razer Phone 2 and confirmed the shell banner or prompt. In this image the [test program](https://github.com/oosexgang/hakios-xnu-kernel/blob/f6255b626910bede2f147b91f763af359119fd9f/tools/qemu-init/main.c) prints that banner after opening the console. This places the run beyond the UEFI handoff, kernel initialization, APFS root mount and execution of the test /sbin/launchd as PID 1.

The Mac was disconnected. There is no native screenshot or serial transcript in this run log. Uptime and ps were exercised in QEMU only. Physical shell input, repeated boots, storage, other CPU cores and iOS userspace have not been demonstrated. BOOT remains a UEFI Enter key. The test did not establish keyboard support inside Darwin.

The verified local application, partition table, EFI image and checksums are preserved under `~/.local/share/bolt-xnu/known-good/bolt-01`. Keep the [next Wi-Fi test](next-test.md) separate from this baseline.
