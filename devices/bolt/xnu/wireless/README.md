# Bolt Wi-Fi bench test

This prototype sends the Razer Phone 2 XNU boot disk over a private Wi-Fi link to an ESP32-S3. After verification the board turns the radio off and serves the disk to UEFI over USB. The Razer still boots through the Simple Init menu. Only the physical BOOT button can generate Enter. The ESP32 has no shell, remote keyboard API, or link to the running XNU console.

## Bench procedure

1. Disconnect the Razer and use COM alone on the Mac. Keep the phone charging separately.
2. Start `live.py` with the lab Python. The local Mac launcher `~/.local/share/bolt-xnu/wireless/Bench.command` also opens the private Wi-Fi details locally. Keep these out of shared screenshots.
3. Tap and release RST. About one second later hold BOOT for one second and release. Holding BOOT during reset can select the ROM downloader. The listener prints `STAGE ready` on COM.
4. Join the BoltStage Wi-Fi network on the Mac. Its local name and password are the two lines of `wireless/pair/wifi.txt` under the lab folder. This temporarily disconnects a Mac using Wi-Fi for internet. The helper checks en0 on this Mac. It waits for the board's subnet, sends a challenge and requires the paired reply before sending the image.
5. Look for a receipt for 5,366,784 bytes, followed by `STAGE verified=1`, `BOOT_ENTER enabled=1` and `BOLT ready=1 bytes=5366784 radio=0 saved=1`. Rejoin normal Wi-Fi if needed. A matching image is compared in place. The serial status reports that the USB stack started. Only an actual USB host can demonstrate enumeration.
6. For the subsequent phone test unplug COM. On the Razer's Simple Init icon grid connect just the ESP32 USB port through the known adapter. Leave BOOT alone for the first few seconds. Then use volume to navigate and BOOT as Enter. Choose UEFI Boot Menu, then Espressif Razer XNU RAM Boot. Refresh if needed. Photograph the Darwin banner and prompt. A previous full keyboard caused a firmware exception. Avoid hotplugging at the white menu.

With no button held after reset, verified media should start offline. A staging timeout also falls back to any valid installed disk. If no valid image remains, repeat the physical staging sequence. The original wired image is in `known-good/bolt-01` under the lab folder.

### Optional Mac-assisted join

For a temporary network switch, launch `~/.local/share/bolt-xnu/wireless/Join and test BoltStage.command` instead of the manual helper. This runs `live.py --join`. The Mac waits for the physical staging sequence, looks for that exact network name and reads the password from the pairing file. It never prints the password. Internet access will drop during the test. Rejoin your usual Wi-Fi afterward if needed. The helper runs the local Swift source with the system Swift interpreter, which successfully found and joined the board during the live test. The standalone compiled helper missed the network on both attempts. The launcher is for COM bench use only.

## Rebuild and reproduce

This follows the [Bolt build](../README.md) on the original Apple Silicon Mac. It needs the existing lab, PlatformIO, pyfatfs, cryptography, pyserial, Homebrew OpenSSL 3, QEMU and the original disk. Run in this directory.

```sh
lab="$HOME/.local/share/bolt-xnu"
"$lab/.venv/bin/python" -B build.py
"$lab/.venv/bin/python" -B test.py
```

Neither command writes a device. The initial build creates a local pairing under `$lab/wireless/pair`. The P-256 private key stays on the Mac. The generated firmware, project output and local header contain private Wi-Fi and link material. Do not publish them. Rebuilding with a different pairing requires a wired board update. The sender pins the complete FAT disk and ARM64 EFI hashes from the photographed run. Future builds must be reviewed and pinned separately.

The host test uses the actual sender and the same C++ staging and USB read routines over loopback. OpenSSL and an in-memory flash model replace the ESP32 crypto and storage adapters. Tests cover a blank device, an identical image, recovery from corruption, invalid signatures, wrong key, replay, oversize, short data, changed data, out-of-range reads, and refusal of the reconstructed USB disk on a non-Razer QEMU board. These checks do not measure radio performance or prove a second native boot.

## Layout and limits

The app occupies up to 0x120000 bytes at 0x10000. The data partition starts at 0x130000 and ends before 0x670000. It holds a 4 KiB metadata page and up to 5,500,928 disk bytes. NVS, OTA metadata, SPIFFS and coredump keep their original locations. The 16 MiB USB disk is read-only and zero-filled after the stored prefix. The ESP32 has space for only one staged disk.

The [ESP32 access point](https://docs.espressif.com/projects/arduino-esp32/en/latest/api/wifi.html) accepts one station for a 120 second window on TCP port 37651. Each side supplies a fresh 16-byte challenge. HMAC-SHA256 authenticates the handshake and receipt. A signed little-endian header binds the board challenge to the disk length, EFI extent and SHA-256. The board checks the signature before erase. It compares an identical disk byte for byte and skips all stage erases. A changed image replaces the sole slot. Losing power while writing a replacement can leave it offline. The board writes the header last and verifies flash again before USB startup. No disk contents change during USB use.

USB read flags show data requests only. A separate output path in XNU would be needed for kernel messages, and another transport or larger medium for a full OS image.
