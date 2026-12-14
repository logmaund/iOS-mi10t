# Main-thread timers and Mach port delivery

The `--runloop` mode extends [the main queue](mainqueue.md) with a project event loop backed by XNU's `kqueue`. One kernel queue watches a timer, a Mach receive right and a worker signal. The callbacks determine what happens next and the last callback stops the loop.

## Paired results

On December 14, 2026 two independent builds each passed eight QEMU boots. Each boot ran two overlapping clients and a fresh third launch. These figures cover the final callback-driven loop across both builds and exclude the pilot.

| Profile | ARM64 | ARM64e | Boots | Launches | Timer events | Mach messages | Worker signals | Main callbacks |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 8 | 24 | 48 | 48 | 24 | 144 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 8 | 24 | 48 | 48 | 24 | 144 |

On each architecture the interpreter, lifecycle, closure, main client and helper objects, root image and RAM payload matched byte for byte across builds. All library records and profile outcomes matched. The host rejected 1,204 modified transcripts per build. On each architecture, checks on private copies also rejected 21 changed files, one altered ARC import and a stale lifecycle object paired with its matching older archive. The preceding main queue suite passed all eight regression boots.

## Sequence within each client

| Kernel event | Main-thread work |
| --- | --- |
| One-shot timer | Ask a worker to send two distinct messages to the task's receive right. |
| First Mach notification | Receive message 7101. Once the worker confirms both sends, poll the queue. The second message must be invisible while the source is disabled. Arm the timer again. |
| Rearmed timer | Reenable Mach notifications. |
| Second Mach notification | Receive the pending message 7102. Ask a worker to enqueue two blocks and signal the main thread once. |
| Worker signal | Run both blocks in FIFO order. The second requests a stop. |

[The guest](runloop.h) creates and cancels a separate timer before starting the sequence. Each relative timer has a 12 ms interval. A delayed read can report more than one elapsed interval. The test requires exactly two timer events, each with a positive count, and rejects any delivery from the cancelled timer. It verifies the port, message size, IDs, order, callback thread, queue boundaries and disposal counts. After the final callback it waits for both workers' submissions to retire, reenables port notifications, polls for leftover events, removes the sources, drops the receive right and closes the queue.

The main consumer takes a snapshot of the last queued item under the scheduler lock. It releases that lock while invoking each block so a callback can submit more work. A worker may post the next batch during the current callback. Only the items in the snapshot belong to the current event. All blocking event reads have a five-second timeout.

## Scope

The guest uses XNU system calls, [the project's Mach message helpers](../../../mach/ports.h), source-built Apple dispatch and Blocks functions and a project scheduler. The messages travel between threads of one task on a single virtual CPU. Readiness can precede a wait. The test measures delivery and ordering. Wake latency remains unmeasured. Apple’s Core Foundation event loop, interprocess service startup, SpringBoard and phone hardware fall outside this test. The iOS cache stays read-only.

The [asynchronous service test](rpc.md) uses the same event wait and main queue consumer with a separate provider process.

## Reproduction

Use the [paired lab](../../../../../../paired-qemu.md) and [main queue dependencies](mainqueue.md#reproduction). From the local fork root run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --runloop
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --runloop
```

The paired runner includes this mode with `--startup`. The private inputs, boot records and serial logs are in `$lab/storage-lab/pac-kernel/apple-runloop`.
