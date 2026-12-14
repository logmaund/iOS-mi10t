# Concurrent Mach replies and dispatch sources

The `--queues` workload builds on [Mach channel delivery](mach_channel.md). It exercises four outstanding requests, two serial queues backed by different XNU worker threads, a receive source and a one-shot timer. The existing scale test still uses a separate service process. The new batch uses an in-task peer and real XNU Mach rights so the test can decide when to reply or withhold a reply.

## What the guest checks

1. The main thread creates two labeled serial queues on the [existing worker pool](dispatch.md). The label has independent storage. A third client queue is refused until one of the two slots is released.
2. The channel submits four messages with distinct reply ports. An attempt to reuse the first port and an extra submission at capacity must both return unsent. The peer checks the four request IDs and then checks that its receive source has no fifth event.
3. The [source adapter](queue_sources.h) registers the receive port with XNU kqueue using EV_DISPATCH. The owner pumps one event at a time. The worker consumes a single message and rearms the source on return. The job retains the received send-once right.
4. The peer replies to job 2 first. Its hook signals entry and waits for job 1. The other queue is suspended twice before delivery. One resume leaves job 1 queued. The second resume lets that hook run. The two hooks rendezvous, verify different pthread identities, and check the reply ID and local port against each submission. Both release their receive rights. There is one virtual CPU, so this tests overlapping work and scheduling.
5. Jobs 3 and 4 still have pending replies. One queue is suspended before two calls to cancel the channel. The test requires a disconnect for each outstanding job, with no further successful reply. The final cancellation event must wait until both hooks have returned to the main queue. The peer disposes of the withheld rights. The Mach source cancellation handler releases the underlying port.
6. The timer block waits at a gate. The owner cancels twice during that wait and then releases the gate. Its mandatory cancellation handler must run exactly once, after the timer block finishes. The test releases both sources and both queues, then verifies queue slot reuse. The surrounding client checks the allocator at shutdown.

The first paired trial exposed a callback selection bug. The first job and its enclosing batch can have the same address. Both cases remain in the [test fixture](queue_sources_lab.h). The hook now reads a shared leading field identifying the reply queue. The channel indexes outstanding jobs by reply port and clears the matching registration before handing the message to a callback.

## Cache comparison

| iOS 27 build 24A446 | Imported names | Matches with --channel | Matches with --queues | Strong names still absent |
| --- | ---: | ---: | ---: | ---: |
| libxpc | 328 | 45 | 64 | 262 |
| Core Foundation | 885 | 50 | 61 | 824 |

The 19 new libxpc name matches comprise 17 functions and two data symbols. The [host check](../../frameworks.py) requires definitions for both source descriptors and direct branch targets for all 17 functions in each linked interpreter. A host-only test removed each definition or call target individually in the tool output. All 72 omissions were rejected across ARM64 and ARM64e. The guests independently compare the finished interpreter with the read-only Apple cache. The two source type objects are private descriptors for our adapter. Apple code may expect a different layout.

## Paired results

On December 14, 2026 two independent builds passed the following boots. Counts combine the two successful builds and exclude the first routing failure.

| QEMU profile | ARM64 | ARM64e | Boots | Client launches |
| --- | --- | --- | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 8 | 24 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 8 | 24 |

Each build rejected 1,500 altered transcripts. The interpreters, RAM disks, cache comparisons, summaries and measured log lines matched across builds for each configuration. These results cover virtual hardware.

The [scheduling workload](scheduling.md) extends the two-queue baseline with target chains, priorities, synchronous calls and adjustable timers.

## Limits

The channel has one submitting thread, four pending reply registrations and two additional serial queues. The caller must keep target queues alive until callbacks drain. The channel still requires queued sends and send barriers to drain before cancellation. The project uses explicit event pumping, default queue attributes, simple messages and a one-shot timer scheduled for the next guest millisecond. It does not implement general queue targeting, priority propagation, arbitrary timer deadlines or all dispatch object types. No Apple framework or SpringBoard code runs from the cache.

## Reproduction

With the [paired lab](../../../../../../paired-qemu.md) and private 24A446 inputs, run from the fork root

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --queues
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --queues
```

The `--startup` runner includes this workload. Reports and logs are under `$lab/storage-lab/pac-kernel/apple-mach-queues`.
