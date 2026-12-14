# ARC callbacks on the main thread

The `--mainqueue` workload extends [the Blocks test](blocks.md). A worker sends messages to two objects and posts a result to the main thread. The main thread runs callbacks in order, waits for another worker submission and handles an explicit stop request. All work runs in the project interpreter before the application constructors.

## Paired results

On December 14, 2026 two independent builds each passed eight QEMU boots. Every boot ran two overlapping clients and one fresh launch. The counts combine the two final builds and exclude the earlier single-wake experiment.

| Profile | ARM64 | ARM64e | Boots | Launches | Main callbacks | Weak slots cleared by final release |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 8 | 24 | 96 | 48 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 8 | 24 | 96 | 48 |

The client, register helpers, lifecycle and closure objects, linked interpreter, root image and RAM payload matched byte for byte between builds on each architecture. All library records and profile outcomes matched. The host rejected 1,156 changed transcripts per build. On private copies, it rejected 21 altered files and a changed ARC call per architecture. A separate rebuild of the earlier Blocks workload passed eight boots and kept the baseline class runtime object, library and application byte-identical.

## What one launch checks

1. The [ARC client](main_client.m) captures a derived counter strongly and a base counter weakly. The caller releases its ownership of the derived counter before allowing the worker to run. It retains the base counter through the first worker callback.
2. The worker sends `transform:` to both objects with input 20. The derived override returns 40 and the base method returns 21. The worker queues the first two main-thread callbacks. After it retires, the main thread releases the base counter, clearing the first pending weak reference.
3. The first main callback inherits `adjust:` from the base class and gets 43. Messaging the cleared observer returns zero. The callback queues another block that captures its own receiver weakly. Disposal of the first callback releases the last strong reference and clears that weak slot.
4. The previously queued callback must observe 21 before the nested callback sees a nil receiver. This tests FIFO order during nested submission. The nested callback starts a second worker job. A gate prevents the worker from posting until the main queue is empty and the main thread transitions to a condition wait. The final callback verifies the original input and stops the loop.
5. Each launch checks both object destructions, all weak slots cleared, six new blocks disposed, two worker submissions retired and an empty main queue. The underlying suite also checks worker joins and a drained heap.

## Implementation limits

[The counter runtime](main_objects.h) registers two classes in memory. The compiler's two selector entry points call a shared dispatcher. It searches the class and its parent using the [same relative method tables and lookup code](../../../dynprobe/class_lookup.h) as the project class library. The methods use a single integer argument and result. ARC generates ownership calls and capture helpers. Project functions implement those calls, including a 16-slot weak registry whose lock serializes promotion with final release.

[The main queue](main_lab.h) uses the existing source-built Apple dispatch and Blocks functions, a project FIFO consumer and bounded XNU condition waits. These single-vCPU tests deliberately order the releases. They cover a controlled event loop with two wake cycles. They do not exercise multicore races, arbitrary Objective-C signatures, Apple's prebuilt Objective-C runtime, Core Foundation event sources, UIKit, SpringBoard or phone hardware. The iOS cache remains read-only.

The [event loop test](runloop.md) adds XNU timers, Mach port readiness and worker signals.

## Reproduction

Use the [paired lab](../../../../../../paired-qemu.md) with the [Blocks dependencies](blocks.md#reproduction). From the local fork root run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --mainqueue
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --mainqueue
```

The paired runner includes this mode with `--startup`. Look under `$lab/storage-lab/pac-kernel/apple-mainqueue` for the input inventory, hashes and serial logs.
