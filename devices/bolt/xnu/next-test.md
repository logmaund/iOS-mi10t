# Wi-Fi delivery test

The [wireless bench prototype](wireless/README.md) implements the first stage below. Its hardware results are tracked in the [run log](results.md).

The original XNU test uses a fixed read-only USB disk and no radio. For the next iteration, keep the ESP32 connected to the Razer as a USB device. The Mac can send the image over Wi-Fi. The Razer firmware has already demonstrated USB mass storage support, so no PXE firmware on the Razer is needed.

First try staging the entire compressed image on the ESP32 while USB storage is offline. Check the complete length and a signed manifest against a locally paired public key. Make the verified image visible before using the UEFI boot menu. Keep the keyboard button local. Never change disk contents during a mounted session. The current 5.1 MiB EFI file leaves room on the 8 MiB chip for a small resident firmware and one staging area, but no second full image. An interrupted upload should keep storage offline until replaced.

For delivery after an EFI app starts, a later test can put a small receiver in the firmware menu. It would use an explicit block-read protocol with sequence numbers, a timeout and integrity checks before handoff. First prove the transfer with test data in QEMU. Check the real USB polling limits and power draw before a kernel attempt. The Razer has already shown hotplug errors. Keep COM disconnected when the phone powers the board.

References include Espressif's [USB device stack](https://docs.espressif.com/projects/esp-usb/en/latest/esp32s3/usb_device.html) and [HTTP server examples](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/protocols/esp_http_server.html).
