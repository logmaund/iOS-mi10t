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
