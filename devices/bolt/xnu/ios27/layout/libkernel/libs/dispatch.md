# Asynchronous dispatch and groups on XNU

The `--dispatch` workload extends [the synchronization suite](sync.md). Each project interpreter runs 32 function callbacks before the client constructors. It reuses two joinable pthread workers across a serial queue and a queue with two execution slots.

## Paired results

Both builds passed all eight boots on December 14, 2026. Each boot ran two overlapping clients and a third fresh launch. The interpreter, lifecycle object, root disk and RAM payload matched byte for byte between builds for each architecture. The library records and outcomes matched for each CPU and profile.

| QEMU profile | ARM64 | ARM64e | Launches over both runs | Callbacks |
| --- | --- | --- | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 24 | 768 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 24 | 768 |

The host rejected 1,060 altered transcripts per run. Separate negative checks rejected changes to all four Apple inputs, four generated includes and the archived lifecycle object on each architecture.

## Which parts run

The [builder](../../apple_build.py) pins the Apple source files by SHA-256. It stages selected function bodies, macros and license notices from [libdispatch-1415.100.11](https://github.com/apple-oss-distributions/libdispatch/tree/a641558f447659d90ad002ef0ee6f0212273fbfc/src) in the private build directory. The host checks the staged source and sections, archived lifecycle object, interpreter symbols, embedded guest files and serial log.

| Apple input | Code used in the guest |
| --- | --- |
| `queue.c` | Function-based asynchronous submission and marking barrier work |
| `inline_internal.h` | Continuation initialization and submission, grouped callout, FIFO push and pop, notification snapshots |
| `semaphore.c` | Semaphore creation, polling, waiting and signaling, group creation, enter, leave, wait, async and notification functions |
| `semaphore_internal.h` | Group generation and count definitions |

[The adapter](dispatch_adapter.h) supplies private object layouts, atomic operations, reference accounting, early heap storage and XNU address waits. [The scheduler](dispatch_lab.h) chooses ready work under the pthread mutex, enforces queue width and barrier exclusion, wakes idle workers and runs callbacks outside the lock. The scheduler serializes queue access. Group notifications are registered while the final leave is gated or the group is empty.

## Checks in one client

1. Poll an empty semaphore, supply a permit and consume it immediately. An invalid negative initial count must be rejected. An empty group must be ready.
2. Submit one ordinary serial callback and 16 grouped callbacks. Hold the first callback until the parent reaches the group wait path. A nonblocking poll must time out. Check all 17 callback indices in order on worker threads.
3. Verify that two queued notifications run in order, then register a third against the now-empty group. That callback must also execute on a worker.
4. Reuse the group. Two callbacks must start on distinct workers and both decrement a zero-count semaphore before either is released. The barrier must run alone after both finish. Eight subsequent jobs each claim a distinct bit after the barrier. A fourth notification checks the completed bitmask.
5. Check both group generations, all 32 retired callbacks, empty queues, balanced object references and drained semaphore permits. Join both workers and verify that all ten stack and thread-record pages have been reclaimed. The existing allocator test checks for an empty arena after the client exits.

## Scope

This covers source-built function callbacks under the project's interpreter. The single-vCPU profiles demonstrate overlapping work with ordered synchronization. Multicore execution, Apple kernel workqueues, Blocks, QoS propagation, vouchers, cancellation, arbitrary dispatch deadlines and the iOS main run loop remain untested. The lab implements NOW and FOREVER waits with a bounded test timeout. The iOS shared cache stays read-only and SpringBoard does not run here.

The [Blocks suite](blocks.md) extends this workload with compiler-generated captures and contended one-time initialization.

## Reproduction

Use the [paired Mac lab](../../../../../../paired-qemu.md) and [earlier library inputs](README.md#reproduction) with the above revision in `$lab/xnu-12377-hakios-deps/libdispatch`. From the fork root run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --dispatch
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --dispatch
```

The paired runner includes this mode with `--startup`. Look under `$lab/storage-lab/pac-kernel/apple-dispatch` for its input inventory, boot records and logs.
