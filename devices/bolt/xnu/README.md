# Bolt XNU RAM boot

The Razer Phone 2 reached the test shell on December 13, 2026, as shown in the [photographed hardware result](results.md#native-razer-result). This is an experimental single-core Darwin kernel with a small HakiOS test environment. It has no iOS userspace, cellular service, GPU acceleration, or Android storage driver. The Mi 10T remains on its separate UniXNU profile.

## Current internal boot

[USB Test 10](usb-log/test10.md#verified-on-the-razer-phone-2) on boot_b ran a C program with memory allocation, console output and APFS file reads. [USB Test 09](usb-log/test09.md#verified-on-the-razer-phone-2) passed both shared and indirect dependency checks with two local libraries. [USB Test 08](usb-log/test08.md#verified-on-the-razer-phone-2) ran a dynamically linked ARM64 program with a custom single-library linker. The [diagnostic halt](usb-log/test08.md#why-the-screen-says-cpu-halted) is intentional. [USB Test 07](usb-log/test07.md#verified-on-the-razer-phone-2) passed fork, separate program launch, pipe, Mach IPC and kqueue checks on the phone. [USB Test 06](usb-log/test06.md) selects the Razer virtual timer interrupt. [USB Test 05](usb-log/test05.md) introduced a second ARM64 executable and process, IPC and timer checks. [USB Test 04](usb-log/README.md#verified-razer-capture) previously returned 18,161 bytes of XNU kernel text to the Mac. It uses the direct cable. In the Darwin XNU menu entry, press either volume key at the yellow prompt for a one-shot capture, or wait eight seconds for normal boot. Leave the ESP32 disconnected for this build.

## Storage experiment on the Mac

[The iOS 27 storage test](ios27/README.md) mounted three APFS volumes together under XNU from a single emulated USB data disk. The [combined image](ios27/storage/README.md) also boots Darwin from that same virtual stick. The Razer remains on Test 10.

## Earlier ESP32 hardware run

1. Charge first. Start the Razer’s existing Renegade 2301.1 firmware and go to the graphical Simple Init grid. Keep the board unplugged until the grid is ready. Earlier tests saw USB hotplug errors and a keyboard crash in the white setup menu.
2. Remove COM from the Mac. Use the Razer adapter and the board’s USB port. Leave BOOT released until the menu settles. Use volume to move and tap BOOT to select UEFI Boot Menu. Refresh if necessary. Choose the Espressif Razer XNU RAM disk. Leave unrelated storage entries alone.
3. Film the display from selection through the last message. The loader prints the framebuffer, timer and exception level. A STOP line means the loader refused the handoff. A jump address means it tried the handoff. Only kernel output such as **Darwin Kernel Version** confirms execution. The PID 1 message and prompt are a later milestone.
4. BOOT only sends Enter while firmware handles USB. The test root has a console, but the Razer has no working keyboard driver in this build. The first run is a display test of actual kernel output. A hang can require a manual restart. Do not select the Razer binary on another phone.

## What changed

- The board files use the [stock CPU and GIC data](../bolt.json) and [measured framebuffer](../razer-native.json). Confirmed timer frequency is 19.2 MHz. Hardware timer interrupt delivery is unverified. The 2 MiB peripheral window is a choice for this experiment. The board has no storage section.
- The boot image contains the ARM64 kernel, APFS disk and a fixed verbose command line. The loader uses UEFI conventional memory and caps the claim at 1.5 GiB. It checks the real display geometry, framebuffer address, pixel format, timer, EL1 and CPU affinity before entering the kernel. A CRC checks the unpacked payload.
- The standalone entry omits the USB recovery command loop and disk logging. It uses no phone flash or permanent installation step. The build disables the Qualcomm UFS driver and excludes storage writes from the loader. UEFI stays resident. Firmware behavior and kernel stability on this device remain experimental.
- Both test applications use the same Mach-O and RAM disk. The emulator uses an independent virtual board entry. A host run cannot validate Razer interrupts, CPU state, memory attributes or display refresh.

## Mac build

The source workspace is under `~/.local/share/bolt-xnu` to avoid iCloud eviction. The development machine used macOS Command Line Tools 26.5, Git, GNU awk, Homebrew LLVM and LLD 22, Python 3.14 and QEMU. The kernel was linked with Apple's Command Line Tools. The test system uses a placeholder device identity. The compiler's macOS sysroot warning during the freestanding test program build did not prevent the QEMU shell from running.

From this directory, the following commands build and test locally without uploading. Leave the local Enter project staged as described in [the ESP32 notes](../../../bridge/README.md). The ESP32 stage uses a separate Python 3.12 virtual environment with PlatformIO 6.2.0, pyfatfs 1.1.0 and setuptools below 81.

```sh
lab="$HOME/.local/share/bolt-xnu"
bash build.sh "$lab"
python3 compress.py "$lab"
python3 test_media.py "$lab" packed
"$lab/.venv/bin/python" esp_disk.py "$lab"
python3 check_disk.py "$lab"
```

The larger file under `standalone/bolt/EFI/BOOT` can run from a FAT drive. The smaller file under `packed/bolt/EFI/BOOT` is the ESP32 version. The ESP32 project combines the previous two app slots into one. It preserves the locations of NVS, OTA metadata, SPIFFS and coredump. The read-only 16 MiB FAT16 disk stores only the nonempty prefix in flash. Its final zero-filled sectors are synthesized on read. The 16 read flags sample the EFI file and cannot establish kernel entry. The historical Test 05 decoder is unsuitable for these runs.

The private rollback image is `~/.local/share/bolt-xnu/private/enter-full.bin`. Its first 64 KiB came from a direct board read. The rest came from the previous flash backup and known successive firmware images with sector padding. The ESP32 verified the digest of the entire 8,323,072-byte remainder before the backup was saved. Keep that image and the private directory local.

## Source and evidence

- [HakiOS source](https://github.com/oosexgang/hakios-xnu-kernel/tree/f6255b626910bede2f147b91f763af359119fd9f) and [third-party notices](https://github.com/oosexgang/hakios-xnu-kernel/blob/f6255b626910bede2f147b91f763af359119fd9f/NOTICE.md). The UEFI entry adapts HakiOS's APSL 2.0 loader.
- [Apple XNU 12377.121.6](https://github.com/apple-oss-distributions/xnu/tree/ac9718fb1af618d5ce8678d0dc6e8a58f252216f). HakiOS applies its published kernel changes during assembly.
- [7-Zip LZMA decoder](https://github.com/ip7z/7zip/tree/5e96a8279489832924056b1fa82f29d5837c9469/C), Igor Pavlov, public domain. Input hashes are in decoder.sha256.
- Test observations are in [the run log](results.md). Kernel timestamps and FAT volume metadata can vary across builds.
