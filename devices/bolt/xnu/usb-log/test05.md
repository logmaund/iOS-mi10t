# Razer USB Test 05

This experiment checks whether the Razer can run an independent ARM64 Mach-O executable from APFS and report the result to a directly connected Mac. It keeps the [Test 04](README.md#verified-razer-capture) kernel and uses a separate 4 MiB RAM disk. The two programs are the HakiOS test init and [bolt-child](child.c). Apple iOS user programs are absent.

## Run on the Razer

Connect a trusted Mac by data cable and leave the ESP32 detached. Use the local capture helper below. In Simple Init choose UEFI Boot Menu → Darwin XNU. At the yellow USB TEST 05 prompt, wait about one second and tap either volume button. Leave the cable attached. For normal shell mode leave both keys alone for eight seconds.

After receiving PRE from boltlog05, the Mac waits 12 seconds before requesting POST. The loader sets the bolt_diag=5 boot argument only in test mode. PID 1 runs the fixed tests, asks the RAM-only kernel to halt and hands control back to the loader. The loader offers a single buffered log and requests a restart after 20 seconds. No arbitrary host command can be sent through this interface. A hang may require a manual restart.

The [host verifier](userspace.py) looks between the PID 1 markers. It checks the following observations.

- A forked child changes a value in its own memory. The parent keeps its original value.
- The next child executes /bin/bolt-child. This separate binary returns 53 only if its parent is PID 1, its own PID exceeds 1 and kern.ostype reports Darwin.
- A pipe transfers seven bytes and a Mach port handles 64 messages in one process.
- Kqueue reports two 50 ms timer events and a readable pipe with five bytes. The diagnostic uses polling with a zero timeout and a limit on elapsed time and attempts. The regular shell's kevent command is unchanged. A pass does not establish idle wakeup or long-duration timer behavior.

Keep raw files private. A .pre file proves only the USB handshake. A verified capture has a .log suffix. A .partial file can include a completed transfer with one or more unsuccessful tests. Inspect it separately before drawing conclusions.

## Reproduce locally

Run in this directory after the archived Test 04 kernel and the standalone build inputs are available. The packager pins the tested EFI digest. Recheck it independently for any new build.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
out="$lab/usb-log05"
"$py" -B autotest.py "$lab" --pid1
"$py" -B make.py "$lab" --pid1
clang -std=c11 -DPID1_DIAG -idirafter "$out" check_events.c -o "$out/check_events"
"$out/check_events"
"$py" -B check_client.py --pid1
"$py" -B checkpoint.py "$lab" --pid1
"$py" -B package_log.py "$lab" --pid1
```

Run `"$py" -B capture.py --pid1` before selecting the boot menu entry. The helper saves data under `~/.local/share/bolt-xnu/usb-log05/captures`.

## December 13, 2026

QEMU completed the unattended checks and returned 21,554 bytes of kernel and console text. A separate normal boot reached the shell and passed the four interactive checks. The Razer EFI refused QEMU hardware. The Mac tested simulated USB transfers and rejected incomplete results and a wrong child exit code.

Fastboot reported a successful write of 11,896,832 bytes to boot_b after an unsupported automatic super query. B was selected with seven retries and Android A remained marked successful and bootable. Image SHA-256 is `8c0916ad16ad72ce4e83b4be09db1a739752b08c753c03759b2c36b26155c828`. The local image archive is `~/.local/share/bolt-xnu/known-good/usb-log-test05`.

The first Razer trial produced a verified 17-byte PRE. Fastboot reported input and output pipe errors and timed out after 45 seconds with zero bytes of POST. The preflight and unverified partial files are archived under the timestamp 20261213-181543-846131. PRE alone establishes mode selection and an initial exchange with UEFI. It cannot identify the last user-space instruction, halt progress or controller state.

A retry with the same build again received PRE and timed out with zero POST bytes. The operator read “BOLT05 checking kqueue timer” on screen. This establishes that the program reached the timer check. The preceding tests still needed their individual results verified. See [Test 06](test06.md).

## QEMU memory experiment

Run `"$py" -B memory_test.py "$lab"` after building Test 05. This separate virtual EFI requests 4 GiB from a 6 GiB guest. The loader reported a successful 4 GiB allocation, the program reported 4095 MiB, and all five checks completed, including the timer in 100 ms. This uses the 4 MiB test disk. It does not demonstrate that a multi-gigabyte system image fits or that the handset can allocate the same range. The installed firmware retains the 1.5 GiB limit.
