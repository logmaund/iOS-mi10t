# Razer USB Test 02

Use a direct data cable to a trusted Mac. Leave the ESP32 disconnected. The Razer Phone 2 runs a fixed-message test before XNU, then sends one kernel log after XNU returns. The host can read the selected data while the test is running. No remote keyboard, phone storage commands, or interactive debugger are provided.

## Using the test

1. On the Mac run the capture helper below. At the Renegade splash tap Volume Up and enter Simple Init. Open UEFI Boot Menu and select Darwin XNU.
2. Wait through the eight-second yellow prompt for ordinary boot. For a diagnostic tap either volume button while the prompt is visible. The first 300 ms ignore residual keys. The screen explicitly announces normal or test mode.
3. **PRE** uses Qualcomm UEFI USB device mode to offer only the fixed string `BOLT02 PRE XNU USB OK` with a newline. The Mac verifies it byte for byte. If the firmware cannot send it, XNU stays stopped and the loader displays the failure before requesting a reset. Write down the last screen message, event count and byte count.
4. After PRE the loader requests `loader_return_after=15`. The [HakiOS return path](https://github.com/oosexgang/hakios-xnu-kernel/blob/f6255b626910bede2f147b91f763af359119fd9f/arch/arm64/kernel/loader_return.c) transfers control and log data back to UEFI. No USB request should be sent while the single CPU runs XNU. The host waits 24 seconds before its next request.
5. **POST** uses the same firmware protocol instance. The helper accepts the returned file only if both log boundaries and the selected-mode line are present. It separately reports whether the kernel timer marker and Darwin banner were found. The controller event loop has a 90-second deadline per phase. A stalled firmware call can still require a manual restart. After POST the loader waits 20 seconds before requesting a restart.

A `.pre` file proves receipt of a fixed message. Only a validated `.log` contains the kernel capture. A `.partial` file is unverified. A shell prompt by itself cannot confirm either transfer. The USB serial for this build is `boltlog02`. It uses the Fastboot transfer format independently of Android and the Android bootloader. Do not attach a second Fastboot device during capture.

## Mac commands

Use the pinned lab sources and the existing [standalone build](../README.md). Run in this directory. These commands do not flash a device.

```sh
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
"$py" -B make.py "$lab"
clang -std=c11 -Wall -Wextra -Werror test.c -o "$lab/usb-log02/test"
"$lab/usb-log02/test"
clang -std=c11 -idirafter "$lab/usb-log02" check_events.c -o "$lab/usb-log02/check_events"
"$lab/usb-log02/check_events"
"$py" -B check_client.py
"$py" -B package_log.py "$lab"
```

The packager uses an isolated copy of the internal build script with the log EFI hash pinned. The original build and rollback files stay unchanged. To wait for the next hardware capture, run `"$py" -B capture.py` before selecting the menu entry. Output is under `~/.local/share/bolt-xnu/usb-log02/captures`. A completed log can be from a normal return or panic. Check the marker and inspect the contents locally.

## Android alternative

The stock MP and PVT device trees both reserve 2 MiB named pstore. They identify that memory as a removed DMA pool with no map. Neither shows a ramoops node using it. Its address falls inside Renegade's UEFI memory pool. Android A and XNU on B run on separate boots. A post-reboot reader would require demonstrated memory retention, an agreed format and access to that data in stock Android. No test wrote that memory. See the [Linux ramoops documentation](https://docs.kernel.org/admin-guide/ramoops.html).

## Test 02 records

The local event test checked both button choices, normal boot, a single controller startup across both transfers, an empty return, a multi-chunk log and the timeout. The Fastboot loopback fixture checked the two host requests and rejected a bad marker and a truncated log. The QEMU variant skips Qualcomm USB, runs XNU and verifies the expired timer marker inside the returned buffer. The Razer EFI declined QEMU hardware.

On December 13, 2026 Fastboot reported a successful 11,898,880-byte write to boot_b, selected B with seven retries and rebooted. Android A remained successful and bootable. The unsupported automatic super query did not prevent the targeted write. The local archive `~/.local/share/bolt-xnu/known-good/usb-log-test02` contains the image and checksums. The image SHA-256 is `13eacb3e52cef74385867cc020163ff1b8353794f183e184caf8353a1949b8d3`.

## Earlier Test 01 record

The 15-second QEMU build reached the shell and handed 18,972 bytes to the loader. It found the timer marker in the returned buffer. The Razer loader declined the non-Razer virtual platform. The host test exercised chunking, short transfers, size limits and unsupported requests. Neither QEMU test exercises the Razer USB controller.

The firmware includes UsbDeviceDxe and UsbConfigDxe with the matching Qualcomm protocol and event GUIDs. The loader uses the pinned [HakiOS USB startup code](https://github.com/oosexgang/hakios-xnu-kernel/blob/f6255b626910bede2f147b91f763af359119fd9f/arch/arm64/boot/src/usb.c) under its [existing notices](https://github.com/oosexgang/hakios-xnu-kernel/blob/f6255b626910bede2f147b91f763af359119fd9f/NOTICE.md). Static matches cannot establish successful USB enumeration.

On December 13 the Mac Fastboot client retrieved the synthetic log from the [loopback check](check_client.py) using the request `upload`. This only verifies client framing and parsing. The Razer installation used wired Fastboot on boot_b. The previous confirmed image is in `~/.local/share/bolt-xnu/known-good/bolt-02`. The test image is archived separately in `~/.local/share/bolt-xnu/known-good/usb-log-test` with SHA-256 `405d60098435f0d76fcad84c5dbcb97fb6d286d0d8ae9876b5d77f38dbed3bb0`. The A slot remained marked bootable and successful. The ESP32 was unchanged.

Both physical attempts ended at the XNU shell by operator report. An intermediate answer suggested a USB ready or sent message, but the subsequent screen report only confirmed the shell. There is no evidence sufficient to confirm timed mode selection, kernel return, USB device startup or enumeration on this phone. The Mac did not see `boltlog01` during the capture windows and saved no Razer kernel log. QEMU and the local sample are not phone captures.

A next diagnostic should keep the mode visible from the shell, distinguish timer selection from timer expiration, and report USB device state changes on screen. Testing a fixed message under UEFI before XNU starts would isolate the USB connection from the return path. Keep the bounded timer and avoid writes to Android partitions.

### Physical result for Test 02

**PRE passed, POST timed out on the Razer.** The Mac detected `boltlog02` and verified 22 bytes including the newline. The private evidence file is `~/.local/share/bolt-xnu/usb-log02/captures/20261213-163411-698209.pre` with SHA-256 `bb5507ecbdf7a8be11b559f97f0d558b220123b0cd3b90e342a65975a51e8630`. The phone reached the Darwin shell. The host reported pipe-clear errors and the POST transfer timed out after 45 seconds with zero bytes. No hardware kernel log was recovered. The USB device remaining listed does not show that XNU returned to the loader. The timer, the return and the resumed USB interface still need to be distinguished.

After building Test 02, run `"$py" -B checkpoint.py "$lab"` to exercise the timer-independent return in QEMU only. Checkpoint 21 near the end of arm_init returned to UEFI, but with zero bytes of kernel text. The reported 36-byte framed section consists solely of delimiters. The host rejects an empty kernel section. A useful next test would pair this early return with a second fixed USB message so that it can demonstrate post-return USB even with zero log data. This experiment does not replace the phone image.
