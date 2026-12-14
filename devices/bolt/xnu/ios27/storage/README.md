# Boot and data on one virtual USB stick

This Mac-only test boots the ARM64 Darwin experiment from a single emulated USB drive. The same drive holds all three iOS 27.0.1 APFS volumes. The project’s RAM root provides init. Apple files remain data. Neither the Razer nor the Mi 10T can use this QEMU loader.

## Layout and read path

[stick.py](stick.py) makes a local APFS copy-on-write clone of the verified data disk and appends a 64 MiB FAT32 EFI System Partition. The result is 15,057,551,360 bytes. Both GPT copies, the protective MBR, the EFI file and all three original payload hashes are checked. The original image stays intact.

Firmware obtains its source device through the [UEFI Loaded Image protocol](https://uefi.org/specs/UEFI/2.10/09_Protocols_EFI_Loaded_Image.html). It compares the USB paths and GPT partition nodes described in the [UEFI Device Path specification](https://uefi.org/specs/UEFI/2.10/10_Protocols_Device_Path_Protocol.html). Each volume must match its partition number, start, length, partition GUID, container signature and UUID. The controller and USB port path must match the boot partition. These checks identify the expected layout. Only the host computes the full SHA-256 hashes.

The loader requires an idle second core before handoff. UEFI stays on core 0 to serve block reads while XNU runs on core 1. Each request is limited to the original partition bounds and media ID. The strict loader accepts read-only handles. A separate emulator build for writable media forwards reads through [an adapter](source.h) without write or flush callbacks. The guest sees only read-only APFS mounts.

## Reproduce

Start with the [prepared Mac workspace](../README.md#reproduce-on-the-development-mac), including the separate storage kernel and ios27-readonly.img. Use the existing Python environment with pyfatfs, macOS cp supporting copy-on-write, and the Homebrew QEMU tools. From this directory run the following commands sequentially.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
out="$lab/storage-lab"
py="$lab/.venv/bin/python"
clang -std=c11 -Wall -Wextra -Werror -I"$lab/hakios/arch/arm64/boot" source_test.c -o "$out/source_test"
"$out/source_test"
"$py" -Bu stick.py "$lab"
"$py" -Bu bootcheck.py "$lab"
```

The persistent output is storage-lab/qemu-usb-boot.img. The adapter run substitutes a separate EFI binary in a disposable copy. The VM uses a private variables file, no networking and no physical device passthrough. XNU file checks compare mapped pages to regular reads, including a 125 MiB shared cache fragment checked against the Mac. The harness ends QEMU after the test marker. A termination line after that marker is expected.

| Mode | Expected outcome |
| --- | --- |
| single | Boot from one stick, mount three volumes and pass eleven file checks. |
| duplicate | Ignore the three matching partitions on a second USB port and pass the same checks. |
| missing | Blank the app superblock on a disposable clone. Refuse handoff even with a complete second disk. |
| onecore | Stop before handoff when no second core is available. |
| writable | The strict loader refuses the writable virtual stick. |
| proxy | Accept a writable backing device through the read-only adapter and pass all eleven file checks. |

The last two runs use temporary QCOW2 overlays. After each VM stops, qemu-img checks that no sectors were allocated in the overlay. A deliberate 512-byte host write into that disposable overlay must then register. The test detects persisted changes in this VM run. It cannot guarantee physical firmware behavior. The host C test also checks out-of-bounds reads, removal, resizing and changed media IDs.

Serial output is saved under storage-lab/stick-MODE.log. The next physical milestone is a separate Razer-specific test of secondary CPU startup and USB reads. This emulator experiment did not change the phone, the ESP32 or a physical USB drive.
