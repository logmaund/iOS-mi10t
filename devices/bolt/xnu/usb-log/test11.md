# Test 11 · ARM64 worker jobs over wired USB

The diagnostic adds the [ARM64 worker program](../ios27/workers/README.md) after the [Test 10 C runtime check](test10.md). The kernel, earlier dynamic test binaries, linker, libraries, C program and target label match the Test 10 archive. The RAM disk includes only the passing worker binary. The negative control stays on the Mac. No iOS user library runs in this test.

In the diagnostic path PID 1 runs the worker program and then exercises the pipe, Mach and timer checks. The Mac requires a matching Test 11 preflight record, four lines of worker evidence and a distinct child exit code of zero. The regular boot path skips the diagnostics and goes to the shell.

## Local reproduction

Use the saved Test 10 archive and the [workers build](../ios27/workers/test_workers.py). From this directory run

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
out="$lab/usb-log11"
py="$lab/.venv/bin/python"
"$py" -B autotest.py "$lab" --workers
"$py" -B make.py "$lab" --workers
clang -std=c11 -idirafter "$out" -DBOLT_WORKERS -DBOLT_RUNTIME -DBOLT_MULTI -DBOLT_DYNAMIC -DBOLT_ALIGNED -DBOLT_TIMER -DPID1_DIAG check_events.c -o "$out/check_events"
"$out/check_events"
"$py" -B check_client.py --workers
"$py" -B checkpoint.py "$lab" --workers
"$py" -B package_log.py "$lab" --workers
```

The combined QEMU run logged 128 jobs, four TLS destructors, 1,024 synchronized increments, child exit 0 and a 100 ms timer. The normal boot reached the shell and the Razer loader rejected the virtual board. The simulated Fastboot client rejected 37 invalid captures. The 11,902,976-byte boot image passed independent EFI extraction and corruption checks. Its SHA-256 is `633d1a6aa495c05ef8fd63547f15e5d9a453dbb127e5aca6f9c7b84c87984b10`.

For an installed build, start `"$py" -Bu capture.py --workers` on the Mac. Keep the phone directly connected. Select Darwin XNU through Simple Init and tap either volume button during the yellow USB TEST 11 prompt. The diagnostic halts the CPU, returns to UEFI, sends POST and schedules a restart. The receiver looks for `boltlog11` and stores results under `usb-log11/captures`.

## Verified on Razer Phone 2

On December 13, 2026, Fastboot reported an unsupported automatic read of super, then successfully wrote boot_b, selected B and rebooted. A was still marked successful and bootable. The Mac verified the Test 11 PRE and a 23,754-byte POST containing 22,307 bytes of kernel and console output. The board identified itself as bolt, running ARM64 with one processor. The timer check returned 100 ms.

```text
BOLT11 exec /bin/workers
WORK two workers per wave 128 jobs four thread lifetimes
WORK four lazy TLS allocations four destructors all pages reclaimed
WORK recursive entry independent locks foreign unlock rejected early return
WORK 1024 synchronized increments
fork: child 8 ran it and exited with 0
```

This demonstrates the project’s static ARM64 program under Darwin on the phone. It leaves multicore execution, the ARM64e kernel and Apple's iOS runtime untested on this hardware. The wired capture SHA-256 is `66ce4a8463dd6641fa4a1b78ce023bc63d3c6c0d55627d2d80deae3956f728f8`.
