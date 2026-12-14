# ARM64 worker reuse, dynamic TLS and Objective-C synchronization

New shared XNU runs use [both QEMU profiles](../../../../paired-qemu.md). The earlier single-machine measurements below describe the original experiments. The paired checks require fresh profile-specific logs.

The [Razer Test 10 capture](../../usb-log/test10.md#verified-on-the-razer-phone-2) already shows native Darwin running the project's C program on the phone. This experiment builds a separate, statically linked ARM64 program for that same kernel. It boots in QEMU and has a Razer removable-media candidate. The physical Razer has yet to run the new program.

## What the program checks

The [dispatcher](runtime.c) starts two XNU workers and posts 32 numbered jobs to each, with one outstanding job per worker. It shuts the pair down, verifies cleanup and starts a second pair with reversed roles. Across 128 jobs, each worker must keep its thread ID, TLS address and running checksum for the full 32 jobs. The main thread checks each job's completion before reusing that slot.

The [C++ history](storage.cpp) uses a compiler-generated thread-local object and initialization guard. The [TLS implementation](tls.h) keeps a linked list indexed by XNU thread ID. The first lookup maps a 16 KiB page and copies the object's initial value. The guard starts at zero. The worker invokes its registered destructor before removing the page. The dispatcher checks that all four TLS pages and all twenty worker stack pages have been unmapped.

The [Objective-C client](client.m) uses [Clang's synchronized blocks](https://developer.apple.com/library/archive/documentation/Cocoa/Conceptual/Multithreading/ThreadSafety/ThreadSafety.html) on two process-lifetime objects. The [monitor implementation](monitors.h) tracks the owner and recursion depth for each object. One worker holds the first lock twice while its peer acquires the second lock and tries to release the first. The runtime must reject the non-owner. The peer then waits for the first lock. An early return from both nested scopes must release it. The workers subsequently perform a total of 1,024 protected increments.

This is a fixed two-worker dispatch test with two object identities and one TLS variable. It does not provide a general Objective-C runtime, Foundation, a work-stealing scheduler, exception unwinding, or cancellation. All guest boots reported one processor. They exercise interleaving, leaving simultaneous multicore behavior untested. No iOS executable or Apple user library is present.

## Results

| Kernel | QEMU CPUs | Main program | Deliberately skipped update |
| --- | --- | --- | --- |
| Archived Test 10 ARM64 | max and Cortex-A55 | 1,024 increments, exit 0 | 1,023 increments, exit 119 |
| Experimental ARM64e | max and Cortex-A710 | 1,024 increments, exit 0 | 1,023 increments, exit 119 |

The same ARM64 executables and RAM disk were used for all four matrix boots. The packed QEMU build runs only the positive test. It reached the shell on Cortex-A55 three times with the original Test 10 kernel and unchanged packed image. The checker rejected 18 changes to the TLS descriptors or template and 117 altered reports.

The packed QEMU and Razer EFI applications embed the same compressed kernel and RAM disk. Their board checks differ. The Razer build stopped at the expected display or timer mismatch under QEMU, both directly and via a virtual USB disk. This checks the board selection and leaves Razer execution unverified.

## Reproduce on the development Mac

Use the existing [kernel build](../pac-kernel/README.md), verified Test 10 archive, HakiOS checkout, local decoder sources, QEMU, pyfatfs and the existing toolchain. From this directory run

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
"$py" -B test_workers.py "$lab"
"$py" -B controls.py "$lab"
"$py" -B disk.py "$lab"
(cd "$lab/storage-lab/pac-kernel/workers" && shasum -a 256 -c disk.sha256)
```

The scripts operate on local files and virtual hardware. Under `storage-lab/pac-kernel/workers`, `summary.log` records hashes and results. The Razer application is `media/vm/packed/bolt/EFI/BOOT/BOOTAA64.EFI`. The 16 MiB `workers-fat16.img` is a removable-media filesystem, unsuitable for a phone boot partition. This candidate uses the console and returns to the shell. It has no Test 10 USB log export. The existing ESP32 sender accepts only its previously verified disk and has not been changed.

For a future removable-media trial, the success markers are the line `WORK 1024 synchronized increments`, a child exit code of 0, `ARCH finished` and a shell prompt. The installed Test 10 does not contain this new binary.
