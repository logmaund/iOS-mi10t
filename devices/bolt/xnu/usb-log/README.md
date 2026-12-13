# Razer USB log test

This is a post-run capture for the Razer Phone 2 only. The boot menu still points at the internal Darwin app. Waiting through its six-second prompt starts the usual session. Tapping Volume Down during the prompt selects the timed experiment. Keep only a trusted Mac connected over a direct USB data cable. Any connected host with the matching client can read the log during that window. Logs may include system details. Keep them private.

## Data flow

1. The Razer loader checks the same board, compressed kernel and APFS image as the [known internal build](../internal/README.md). It enables `loader_return_after=15` only for the selected test. No writes to Android files or log partitions are enabled.
2. The [HakiOS return mechanism](https://github.com/oosexgang/hakios-xnu-kernel/blob/f6255b626910bede2f147b91f763af359119fd9f/arch/arm64/kernel/loader_return.c) hands the in-memory XNU log back to the resident EFI loader when the timer fires. A hang before this point can prevent capture. The clock starts in XNU, and the visible time at the shell can be shorter.
3. After checking that the loader has a kernel log, the Bolt build tries to start the Qualcomm USB device protocol. HakiOS provides the descriptors and startup sequence. The serial is `boltlog01`. The loader accepts only the completed log request and two static version/product queries. No input to XNU, partition commands or new payloads are supported. It waits for up to 120 seconds in its event loop, then follows the loader's delayed restart path. A stalled firmware call can still hang.
4. The Mac helper waits for exactly one matching device, runs `fastboot get_staged` for that device and checks the log separators before promoting the local file from partial to complete. It reports the timer marker separately. The embedded protocol is independent of Android bootloader Fastboot. ADB is not involved.

## Mac commands

Use the pinned lab sources and the existing [standalone build](../README.md). Run in this directory. These commands do not flash a device.

```sh
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
"$py" -B make.py "$lab"
clang -std=c11 -Wall -Wextra -Werror test.c -o "$lab/usb-log/test"
"$lab/usb-log/test"
"$py" -B package_log.py "$lab"
```

The packager uses an isolated copy of the internal build script with the log EFI hash pinned. The original build and rollback files stay unchanged. To wait for the next hardware capture, run `"$py" -B capture.py` before selecting the menu entry. Output is under `~/.local/share/bolt-xnu/usb-log/captures`. A completed log can be from a normal return or panic. Check the marker and inspect the contents locally.

## Android alternative

The stock MP and PVT device trees both reserve 2 MiB named pstore. They identify that memory as a removed DMA pool with no map. Neither shows a ramoops node using it. Its address falls inside Renegade's UEFI memory pool. Android A and XNU on B run on separate boots. A post-reboot reader would require demonstrated memory retention, an agreed format and access to that data in stock Android. No test wrote that memory. See the [Linux ramoops documentation](https://docs.kernel.org/admin-guide/ramoops.html).

## Test record

The 15-second QEMU build reached the shell and handed 18,972 bytes to the loader. It found the timer marker in the returned buffer. The Razer loader declined the non-Razer virtual platform. The host test exercised chunking, short transfers, size limits and unsupported requests. Neither QEMU test exercises the Razer USB controller.

The firmware includes UsbDeviceDxe and UsbConfigDxe with the matching Qualcomm protocol and event GUIDs. The loader uses the pinned [HakiOS USB startup code](https://github.com/oosexgang/hakios-xnu-kernel/blob/f6255b626910bede2f147b91f763af359119fd9f/arch/arm64/boot/src/usb.c) under its [existing notices](https://github.com/oosexgang/hakios-xnu-kernel/blob/f6255b626910bede2f147b91f763af359119fd9f/NOTICE.md). Static matches cannot establish successful USB enumeration.

On December 13 the Mac Fastboot client retrieved the synthetic log from the [loopback check](check_client.py) using the request `upload`. This only verifies client framing and parsing. The Razer installation used wired Fastboot on boot_b. The previous confirmed image is in `~/.local/share/bolt-xnu/known-good/bolt-02`. The test image is archived separately in `~/.local/share/bolt-xnu/known-good/usb-log-test` with SHA-256 `405d60098435f0d76fcad84c5dbcb97fb6d286d0d8ae9876b5d77f38dbed3bb0`. The A slot remained marked bootable and successful. The ESP32 was unchanged.

Both physical attempts ended at the XNU shell by operator report. An intermediate answer suggested a USB ready or sent message, but the subsequent screen report only confirmed the shell. There is no evidence sufficient to confirm timed mode selection, kernel return, USB device startup or enumeration on this phone. The Mac did not see `boltlog01` during the capture windows and saved no Razer kernel log. QEMU and the local sample are not phone captures.

A next diagnostic should keep the mode visible from the shell, distinguish timer selection from timer expiration, and report USB device state changes on screen. Testing a fixed message under UEFI before XNU starts would isolate the USB connection from the return path. Keep the bounded timer and avoid writes to Android partitions.
