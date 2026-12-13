# Razer USB Test 03

Use a direct data cable to a trusted Mac. Leave the ESP32 disconnected. The Razer Phone 2 can test USB across an early return from XNU without waiting for kernel timers. A separate timed diagnostic can offer kernel text. No remote keyboard, partition commands or interactive debugger are provided.

## Running the test

Start the capture helper on the Mac. At the Renegade splash tap Volume Up for Simple Init. Open UEFI Boot Menu, select **Darwin XNU - Razer RAM boot**, then look for the yellow **USB TEST 03** prompt. Only at that prompt choose the mode. The first 300 ms ignore residual keys. The table lists the UEFI scan codes. The physical volume buttons appeared reversed during the Razer trial. Check the mode reported by the Mac. For normal shell boot wait without pressing either button.

| Action at the yellow prompt | What happens |
| --- | --- |
| Volume Up | The Mac receives a fixed PRE message. XNU returns from arm_init before the shell. If the saved reason is 2 and the checkpoint number is 21, the loader sends **BOLT03 POST CHECKPOINT 21 OK**. |
| Volume Down | Run the previous timed log experiment. The Mac receives a different PRE message. XNU gets the loader_return_after=15 argument. The loader offers the completed log if control returns. |
| Wait eight seconds | Boot the normal shell with diagnostics off. |

The [HakiOS return path](https://github.com/oosexgang/hakios-xnu-kernel/blob/f6255b626910bede2f147b91f763af359119fd9f/arch/arm64/kernel/loader_return.c) gives the return reason and checkpoint number to the resident loader. Checkpoint 21 comes before machine startup and can have zero kernel text. The Mac verifies both fixed messages byte for byte. A .pre file proves receipt before entry. A .post proves the expected return was reported. Neither contains console output. Only a timed run can produce a validated .log file. A .partial file is unverified.

The Mac requests data from boltlog03 using the Fastboot transfer format. This is independent of Android bootloader Fastboot. It pauses eight seconds for the checkpoint path or 24 seconds for the timer path. UEFI starts the USB device protocol once, with a 90-second polling limit per phase. PRE failure stops the diagnostic before entering XNU. After POST the loader requests a reset in 20 seconds. A stalled firmware call may need a manual restart. Any connected host can request the selected test data.

## Mac commands

Use the pinned lab sources and the existing [standalone build](../README.md). Run in this directory. These commands do not flash a device.

```sh
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
"$py" -B make.py "$lab"
clang -std=c11 -Wall -Wextra -Werror test.c -o "$lab/usb-log03/test"
"$lab/usb-log03/test"
clang -std=c11 -idirafter "$lab/usb-log03" check_events.c -o "$lab/usb-log03/check_events"
"$lab/usb-log03/check_events"
"$py" -B check_client.py
"$py" -B package_log.py "$lab"
"$py" -B checkpoint.py "$lab"
```

The packager uses an isolated copy of the internal build script with the log EFI hash pinned. The original build and rollback files stay unchanged. To wait for the next hardware capture, run `"$py" -B capture.py` before selecting the menu entry. Output is under `~/.local/share/bolt-xnu/usb-log03/captures`. A completed log can be from a normal return or panic. Check the marker and inspect the contents locally.

## Android alternative

The stock MP and PVT device trees both reserve 2 MiB named pstore. They identify that memory as a removed DMA pool with no map. Neither shows a ramoops node using it. Its address falls inside Renegade's UEFI memory pool. Android A and XNU on B run on separate boots. A post-reboot reader would require demonstrated memory retention, an agreed format and access to that data in stock Android. No test wrote that memory. See the [Linux ramoops documentation](https://docs.kernel.org/admin-guide/ramoops.html).

## Test 03 records

In QEMU the untimed path returned with reason 2, checkpoint 21 before the shell. The timed path reached the shell and returned 18,972 bytes of kernel text. The Razer EFI declined QEMU hardware. Mock USB events checked both volume buttons, normal timeout, wrong return reason or number, empty logs and the two fixed messages. Loopback Fastboot checked both modes, malformed replies and truncated logs. The inner firmware volume and Razer EFI hash passed independent checks. Image SHA-256 is 38ca277f4533c8580c48a026b61409440b20ec06b163f440dc801aa3a8428dad.

### Physical result for Test 03

**PASS at checkpoint 21, December 13, 2026.** Fastboot reported a successful write to boot_b, B selection and reboot. Android A remained bootable and successful. The first run selected timed mode and transferred its 21-byte PRE. POST timed out with zero bytes. The second attempt used the opposite volume button and the same firmware. The operator reported the checkpoint screen. The Mac verified both USB messages.

| Local file | Contents, followed by one newline |
| --- | --- |
| 20261213-175557-449854.pre | BOLT03 PRE CHECKPOINT 21 |
| 20261213-175557-449854.post | BOLT03 POST CHECKPOINT 21 OK |

The files and the exact firmware are archived in ~/.local/share/bolt-xnu/known-good/usb-log-test03. Verify them there with shasum -a 256 -c capture.sha256 and shasum -a 256 -c SHA256SUMS. No kernel text was expected at checkpoint 21. The fixed second message confirms an early return to the resident loader and a functioning USB transfer afterward. It cannot establish timer delivery or USB state after a full shell boot. The next experiment should request a later synchronous checkpoint after meaningful console output and check for a nonempty payload independently from the return marker.

## Test 02 records

The local event test checked both button choices, normal boot, a single controller startup across both transfers, an empty return, a multi-chunk log and the timeout. The Fastboot loopback fixture checked the two host requests and rejected a bad marker and a truncated log. The QEMU variant skips Qualcomm USB, runs XNU and verifies the expired timer marker inside the returned buffer. The Razer EFI declined QEMU hardware.

On December 13, 2026 Fastboot reported a successful 11,898,880-byte write to boot_b, selected B with seven retries and rebooted. Android A remained successful and bootable. The unsupported automatic super query did not prevent the targeted write. The local archive `~/.local/share/bolt-xnu/known-good/usb-log-test02` contains the image and checksums. The image SHA-256 is `13eacb3e52cef74385867cc020163ff1b8353794f183e184caf8353a1949b8d3`.

### Physical result for Test 02

**PRE passed, POST timed out on the Razer.** The Mac detected `boltlog02` and verified 22 bytes including the newline. The private evidence file is `~/.local/share/bolt-xnu/usb-log02/captures/20261213-163411-698209.pre` with SHA-256 `bb5507ecbdf7a8be11b559f97f0d558b220123b0cd3b90e342a65975a51e8630`. The phone reached the Darwin shell. The host reported pipe-clear errors and the POST transfer timed out after 45 seconds with zero bytes. No hardware kernel log was recovered. The USB device remaining listed does not show that XNU returned to the loader. The timer, the return and the resumed USB interface still need to be distinguished.

An additional Test 02 QEMU experiment exercised a timer-independent return. Checkpoint 21 returned to UEFI with zero bytes of kernel text. The 36-byte framed section consisted solely of delimiters. This motivated the fixed POST message in Test 03.

## Earlier Test 01 record

The 15-second QEMU build reached the shell and handed 18,972 bytes to the loader. It found the timer marker in the returned buffer. The Razer loader declined the non-Razer virtual platform. The host test exercised chunking, short transfers, size limits and unsupported requests. Neither QEMU test exercises the Razer USB controller.

The firmware includes UsbDeviceDxe and UsbConfigDxe with the matching Qualcomm protocol and event GUIDs. The loader uses the pinned [HakiOS USB startup code](https://github.com/oosexgang/hakios-xnu-kernel/blob/f6255b626910bede2f147b91f763af359119fd9f/arch/arm64/boot/src/usb.c) under its [existing notices](https://github.com/oosexgang/hakios-xnu-kernel/blob/f6255b626910bede2f147b91f763af359119fd9f/NOTICE.md). Static matches cannot establish successful USB enumeration.

On December 13 the Mac Fastboot client retrieved the synthetic log from the [loopback check](check_client.py) using the request `upload`. This only verifies client framing and parsing. The Razer installation used wired Fastboot on boot_b. The previous confirmed image is in `~/.local/share/bolt-xnu/known-good/bolt-02`. The test image is archived separately in `~/.local/share/bolt-xnu/known-good/usb-log-test` with SHA-256 `405d60098435f0d76fcad84c5dbcb97fb6d286d0d8ae9876b5d77f38dbed3bb0`. The A slot remained marked bootable and successful. The ESP32 was unchanged.

Both physical attempts ended at the XNU shell by operator report. An intermediate answer suggested a USB ready or sent message, but the subsequent screen report only confirmed the shell. There is no evidence sufficient to confirm timed mode selection, kernel return, USB device startup or enumeration on this phone. The Mac did not see `boltlog01` during the capture windows and saved no Razer kernel log. QEMU and the local sample are not phone captures.
