# Razer USB diagnostics

The current build is [Test 10 with the C runtime verified on the Razer](test10.md#verified-on-the-razer-phone-2). This extends [Test 09 with direct and indirect library calls verified on the Razer](test09.md#verified-on-the-razer-phone-2). It builds on [Test 08 with a dynamically linked test program verified on the Razer](test08.md#verified-on-the-razer-phone-2). It also passed [all five Test 07 checks](test07.md#verified-on-the-razer-phone-2). It retains [the Razer timer correction](test06.md). It uses the [Test 05 user programs](test05.md). The commands below reproduce Test 04.

## Razer USB Test 04

Use a direct data cable to a trusted Mac. Leave the ESP32 disconnected. The loader sends one preflight message and then the XNU boot log. This is a one-shot diagnostic. It does not provide interactive debugging or keyboard input.

## Running the test

Start [capture.py](capture.py) before launching Darwin. Tap Volume Up at the Renegade splash, enter Simple Init, then open UEFI Boot Menu and select **Darwin XNU - Razer RAM boot**. At the yellow **USB TEST 04** prompt tap either volume key after the first 300 ms. For the usual shell, let eight seconds pass without pressing a key.

The Mac requests the fixed PRE message from `boltlog04` using Fastboot's transfer format. It waits 12 seconds before requesting POST so the kernel can use the CPU. The firmware polls for up to 90 seconds per phase. PRE failure stops before kernel entry. A completed POST is followed by a restart after 20 seconds. If firmware stalls, a manual restart may be necessary. A connected host can read the selected test data. Use a trusted computer and keep the logs private.

[The kernel change](kernel.py) adds checkpoint 80 immediately after `load_init_program(p)` returns. Only an explicit request for 80 takes the late return path, which quiesces devices and collects the kernel message buffer. The loader checks return reason 2, number 80, buffer bounds, the init line and the final marker. The Mac independently checks framing, checkpoint, init and message buffer evidence. The diagnostic ends before PID 1 executes in user mode. The shell boot is a separate test. The RAM disk contains HakiOS's small test program at /sbin/launchd.

## Mac commands

Use the existing [standalone build](../README.md) and its pinned sources. Run in this directory. These commands only build and test locally. The kernel build copies the assembled source into a separate directory. The generated kernel includes its build time. Review the new EFI hash after tests and update the packager pin for a new build.

```sh
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
out="$lab/usb-log04"
umask 077
"$py" -B kernel.py "$lab"
"$py" -B ../package.py "$out/payload"
"$py" -B ../compress.py "$out/payload"
"$py" -B make.py "$lab"
clang -std=c11 -Wall -Wextra -Werror test.c -o "$out/test"
"$out/test"
clang -std=c11 -idirafter "$out" check_events.c -o "$out/check_events"
"$out/check_events"
"$py" -B check_client.py
"$py" -B checkpoint.py "$lab"
"$py" -B package_log.py "$lab"
```

Run `"$py" -B capture.py` for hardware capture. In `~/.local/share/bolt-xnu/usb-log04/captures`, .pre records preflight, .log records validated POST and .partial is unverified.

## Test 04 records

QEMU returned 17,935 bytes of kernel text and reached checkpoint 80. The normal QEMU boot reached the shell. Its automated commands checked separate process memory after fork, a seven-byte pipe transfer, 64 Mach port messages and two kqueue timer events. These tests use QEMU serial input and exercise the emulator only. The Bolt EFI declined virtual hardware. Host tests exercised both keys, transfer chunking, invalid checkpoint data, bad framing and a timeout. The firmware build passed independent EFI extraction and application checks. Image SHA-256 is `3de69cf5dec6692e187136228da382899dd5c0f061a13dbbe8833af2629ed1c2`.

### Razer installation on December 13, 2026

Fastboot reported a successful 11,896,832-byte write to boot_b, selected B with seven retries and rebooted. The unsupported automatic super read did not prevent the write. A remained bootable and marked successful. The image, kernel, EFI files, installation log and emulation records are in `~/.local/share/bolt-xnu/known-good/usb-log-test04`. Run `shasum -a 256 -c SHA256SUMS` there to check the artifacts.

### Verified Razer capture

On December 13, 2026 the Mac received the 25-byte PRE and the 19,615-byte POST over the direct cable. The loader reported 18,161 kernel bytes. The Mac independently measured the same length between the delimiters, found the kernel message buffer and init line, and checked the final checkpoint 80 marker. The first successful pair is `20261213-180600-362575.pre` and `20261213-180600-362575.log`. Verify the private copies with `shasum -a 256 -c capture.sha256` in the archive above. The POST SHA-256 is `622c2fc824502f710f59ae0fbc9e4426646509097d6249ff4951ef3481e3c057`. Keep the raw log local because it includes machine and build identifiers.

| Observed on Bolt | Evidence and limits |
| --- | --- |
| Native kernel | Darwin 12377.121.6, board bolt, one CPU, 1.5 GiB reserved by the loader |
| Root | md0, APFS Root, two files, five directories, 4 MiB RAM disk |
| Display | 1125 × 2436 logical, 1440 × 2560 panel, 5760 bytes per row. The driver reports no scan counters. |
| Interrupts | The generic controller lookup failed. The GICv3 driver subsequently reported the virtual timer on PPI 27. The loader measured 19.2 MHz. These messages cannot establish interrupt delivery. |
| Limitations | The log reports a clock warning and failed swap-file creation. GPU and UFS were disabled. This run reached the return from loading the test init and stopped before user mode. |

The Apollo and Bolt host checks also passed from a fresh extraction of the fork's pinned archive. The two phones use different platform definitions. This capture establishes no Mi 10T hardware behavior.

### Unattended user program experiment

Run `"$py" -B autotest.py "$lab"` after archiving the Test 04 kernel. The script makes a separate test root in `~/.local/share/bolt-xnu/bolt-init-check` and boots QEMU. It runs the four fixed checks from the existing HakiOS PID 1 before the first prompt. No keyboard input or hardware writes are required. The host checks the actual output of each command. The December 13 run completed all four checks and reached the shell. The Razer still has the original Test 04 root.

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
