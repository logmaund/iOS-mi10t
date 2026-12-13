# Razer Phone 2 UEFI controls

## Local Enter button

This ESP32-S3 build uses the physical BOOT button for Enter and keeps the read-only Test 05 disk. Bluetooth is disabled. No Mac connection or startup tap is required.

1. Open the graphical Simple Init grid first. Disconnect COM and attach the board’s USB port to the Razer through the working adapter. Leave BOOT released while plugging it in.
2. Wait for USB to settle. Move the highlight with the Razer volume buttons. For a simple check, highlight **UEFI Boot Menu**.
3. Tap BOOT once. Verify that the list opens before pressing it again. Holding the button sends only one Enter. There is no time limit.

Build with `python3 bridge/build.py --enter-only` after staging [Test 05](../devices/shared/test05/README.md). The build runs button and disk checks and writes to `out/enter`. The earlier Bluetooth firmware is backed up locally at `../razer/esp32/private/bridge-v2.bin`. The disk still runs a display diagnostic. No kernel is included.

## Earlier RazerLink Bluetooth build

The Mac reads [Test 05](../devices/shared/test05/README.md) USB activity from the ESP32-S3 over Bluetooth LE. The phone hosts a read-only disk on the board's native USB port. Keep COM unplugged while the Razer powers the board. For Android ADB or bootloader Fastboot, connect the phone directly to the Mac in the corresponding mode. The bridge has no phone console, screen capture or charging path.

## First check

1. Get to the graphical Simple Init grid on the Razer with the adapter unplugged. A full keyboard previously caused a firmware exception on the white setup page.
2. Start `out/bridge/RazerLink watch 90` on the Mac from the fork root. Unplug COM and attach the ESP32 USB port through the known working Razer adapter. Leave BOOT alone. The disk appears after about three seconds.
3. Check for a fresh boot number, disk mode and USB configured. In the graphical UEFI Boot Menu select the Espressif Razer EFI disk. The Mac reports how many of 19 EFI sectors were read. PASS05 and STOP05 reflect reads of result files. Verify the actual panel separately because a firmware cache or prefetch can mislead.
4. If the board needs another run, let the EFI app return first. Charge the phone separately between tests.

## Optional UEFI navigation

Use only on the graphical menu. Tap and release the ESP32 BOOT button roughly one second after power is connected. Holding it through reset can enter the ESP32 downloader. This opt-in adds a USB keyboard interface to the disk for that boot. Renegade can crash during USB enumeration, so try disk-only first.

The board waits for 300 ms of stable USB keyboard readiness. The status line reports whether it is waiting for USB, suspended, missing a keyboard endpoint or settling. A startup USB event records an early stop or suspend before the first stable connection.

Use one Mac client at a time. End the watch before trying controls. Check the highlighted row before each action. Run `out/bridge/RazerLink status` first. Only when it reports **menu armed**, use one of `out/bridge/RazerLink up`, `out/bridge/RazerLink down` or `out/bridge/RazerLink enter` once. An acknowledgement only confirms that USB completed the release report. Check the menu again before continuing. A timeout leaves the selection uncertain.

Another BOOT press, a USB stop or suspend event after arming, any observed full EFI sector, or 90 seconds after opting in disables new actions until a fresh power cycle. No keys are sent on startup. Each action uses a fresh single-use challenge, a three-second validity window and a truncated HMAC-SHA256 tag. Status reads are public to nearby Bluetooth clients and include no console or phone contents. The Mac key and the built firmware containing it stay in the private ignored output directory. Keep both local.

## Rebuild and recovery

Use the same sibling ESP32 environment as Test 05. With its verified disk staged in out/test05, run the following from the fork root.

```sh
sh bridge/mac.sh
out/bridge/RazerLink radio
python3 bridge/build.py
(cd out/bridge && shasum -a 256 -c SHA256SUMS)
```

The scripts test the Mac packets and input policy, rebuild the ESP32 app, reconstruct the disk, and check the embedded sectors and flash layout. They do not upload. For this board the verified pre-bridge Test 05 app is saved at `../razer/esp32/private/display05.bin` with SHA-256 `2f387b85aacdbe5c891f2ad896bdcbab842dedd8ef3175c7813c6d6e7685ecae`. The previous rolling history is in `../razer/esp32/private/prebridge-history.json`. Recovery uses COM alone, the matched ESP32-S3 and the app at 0x10000. Retain the partition table, bootloader and NVS.
