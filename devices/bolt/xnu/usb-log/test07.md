# Razer USB Test 07

[The previous run](test06.md#physical-result) verified the virtual timer and exposed a stack alignment fault in the pipe helper. The loader supplied the argument block at a stack address aligned to eight bytes in that child. The [Arm AAPCS64 stack rules](https://github.com/ARM-software/abi-aa/blob/main/aapcs64/aapcs64.rst#universal-stack-constraints) require 16-byte alignment at a stack access.

[The root builder](autotest.py) saves the incoming stack pointer in x0 for the original arguments, rounds the working stack pointer down to a 16-byte boundary and then branches into C. The build checks for those instructions in the startup binary and verifies that binary is in the APFS image. The kernel is identical to the verified timer kernel from Test 06. The fix is local to the HakiOS test init. Other programs still need to have their entry stacks checked.

## Reproduce

Use the same environment as [Test 06](test06.md). The steps use the archived Test 06 kernel. Run in this directory.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
out="$lab/usb-log07"
py="$lab/.venv/bin/python"
"$py" -B autotest.py "$lab" --aligned
"$py" -B make.py "$lab" --aligned
clang -std=c11 -idirafter "$out" -DBOLT_ALIGNED -DBOLT_TIMER -DPID1_DIAG check_events.c -o "$out/check_events"
"$out/check_events"
"$py" -B check_client.py --aligned
"$py" -B checkpoint.py "$lab" --aligned
"$py" -B package_log.py "$lab" --aligned
```

For an installed Test 07 use `"$py" -B capture.py --aligned` on a trusted Mac. At the yellow USB TEST 07 prompt tap either volume key after one second. The user program still prints BOLT05. Leave both keys alone for the regular shell. Keep raw logs private.

## December 13, 2026

QEMU passed the optional and normal boots with the virtual board's original timer. The Razer EFI rejected the virtual hardware. The Mac parser rejected the earlier process crash on replay and recognized simulated successful transfers with intervening trace lines. The image passed independent extraction and verification. Its SHA-256 is `e57a9b346326acf31d58b763466d7c36c0b59ecf64fd39df8d89b134193c3dca`.

### Verified on the Razer Phone 2

Fastboot wrote boot_b, selected B with seven retries and rebooted. The automatic super read was unsupported. A stayed marked bootable and successful. The Test 06 and Test 07 kernel binaries match byte for byte.

Both USB transfers completed. The 23,097-byte POST included 21,648 bytes of kernel and user console text. It identified board bolt and virtual timer INTID 19. There was no process crash or kernel panic in the capture. The system halted and returned its log to UEFI.

| Check | Hardware observation |
| --- | --- |
| Fork | Child 2 changed its own copy to 2. The parent retained 1. |
| Program launch | Child 3 loaded /bin/bolt-child and exited with 53 after checking Darwin and parent PID 1. |
| Pipe | The separately spawned echo process, PID 4, delivered all seven bytes including the newline. Test 06 returned zero. |
| Mach IPC | A process sent and received 64 messages over its own port. |
| Kqueue | Two 50 ms timer events arrived in 99 ms. A separate pipe with five bytes was readable. |

The host simulator also booted the regular shell. The verified phone run used diagnostic mode. The fixed entry belongs to the test executable. These results cover static ARM64 programs, one CPU, the firmware display and a RAM disk. They do not verify a dynamic linker, an iOS launch environment, GPU, touch, persistent storage, swap or suspend. The log still shows failed swap-file creation.

Keep raw logs and device identifiers private. Run `shasum -a 256 -c SHA256SUMS` and `shasum -a 256 -c capture.sha256` in `~/.local/share/bolt-xnu/known-good/usb-log-test07`. The hardware capture stem is `20261213-182915-662684`. The POST digest is `32659cfa9155d8678d771945c5298de123adb7b707ba92f46081e6c1acfd5abf`.

### Next engineering checks

1. Check the kernel's initial stack placement across different argument and environment lengths. A local fix to one startup routine cannot establish general ABI compatibility.
2. Exercise a dynamically linked test built from available source and verify library loading separately from the current static programs.
3. Plan separate read-only delivery of a larger root. The current packager limits the entire raw payload to less than 64 MiB. The diagnostic image has a 4 MiB root. The 4 GiB test used QEMU only. An iOS build would also need the corresponding user-space files and a compatible board configuration.

### After POST

The operator confirmed a single restart back to the firmware menu or shell. The loader prints its restart notice after POST, waits 20 seconds and calls reboot. The kernel log shows CPU halt and driver shutdown. HakiOS printed user exception traces during execution, then completed all five checks. There was also a failed NVRAM sync with no controller. No NVRAM persistence is established. This one restart matches the diagnostic design. Normal mode skips the diagnostic and the requested halt.
