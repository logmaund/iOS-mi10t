# Queue targeting, priorities, synchronous calls and timer deadlines

The `--scheduling` mode extends the [concurrent reply test](queue_sources.md) in both project interpreters. The guest uses two XNU pthread workers, five client-created serial queues and the existing two internal queues. The virtual machine has one CPU.

## How work runs

[The scheduler](scheduling.h) inspects the first item on each ready client queue while holding the pool lock. An item needs its queue and every target up to the root to be idle and resumed. The worker reserves all of them before releasing the lock to run the callback. Returning the chain and signaling a synchronous caller happen under that same lock. A pending submission retains its queue, and each child retains its target.

Asynchronous work inherits the nearest explicitly assigned quality of service (QoS) class on the target chain. The scheduler prefers higher classes and then higher relative priorities, with submission order breaking ties. A serial queue's own items remain FIFO. The two internal queues are checked first. Priority affects the choice of the next item on a client queue. It does not preempt a running callback or change XNU thread priorities.

The [guest test](scheduling_lab.h) suspends a common root, submits utility work first and fills two higher-priority queues. A leaf inherits its parent's priority. The required order after resume is leaf, parent, leaf, lower relative priority, utility. While the first callback waits at a gate, the test checks that its entire chain is reserved. It also checks invalid priorities, cycle rejection, immutable targets and a final submission that retains the queue hierarchy after the owner releases its references.

Both synchronous variants use the same queues and worker pool. A function call must observe a preceding asynchronous write and publish its own result before the caller continues. A borrowed block then runs through two levels of targets. Synchronous submission is restricted to the main owner thread and uses the default scheduler rank. The test uses runnable queues. Retargeting supports idle mutable client queues and inactive sources.

## Timer behavior

[The timer adapter](dispatch_timer.h) reads the ARM virtual counter and converts nanoseconds using XNU's timebase ratio. A kqueue absolute Mach deadline drives each delivery. A late wakeup advances to the next deadline on the original interval schedule and skips missed intervals. The owner still pumps events explicitly. The adapter requests the earliest allowed delivery and ignores optional leeway. It supports uptime deadlines only.

The guest queues a callback behind a suspended queue, resets the source to a disabled deadline, resumes the queue and requires zero calls. It then checks three periodic deliveries, replaces the next period with a delayed one-shot and checks that cancellation runs once. Arithmetic checks cover underflow, saturation and skipped periods. Timer checks verify ordering and deadlines without assuming an exact host scheduling delay.

## iOS 27 build 24A446 comparison

| Imported symbol | libxpc | Core Foundation |
| --- | --- | --- |
| `_dispatch_queue_attr_make_with_qos_class` | Yes | Yes |
| `_dispatch_queue_create_with_target$V2` | Yes | Yes |
| `_dispatch_set_target_queue` | Yes | No |
| `_dispatch_sync` | Yes | Yes |
| `_dispatch_sync_f` | Yes | No |
| `_dispatch_time` | Yes | Yes |

The Mac checks strong libxpc imports, linked definitions and direct branch targets in both interpreters. A separate host check removed each definition or branch target or changed the corresponding import to weak. Both interpreters rejected all 18 changes apiece. Each guest reads the linked definitions and Apple's read-only cache independently. Matches rose from 64 to 70 of 328 libxpc names and from 61 to 65 of 885 Core Foundation names. These tests run project clients and implementations. They do not load Apple framework code for execution or establish binary compatibility.

## Paired results

Two independent builds on December 14, 2026 produced the same interpreters, RAM images, import reports and measured log lines. Each build rejected 1,548 altered transcripts. The earlier queue workload also passed eight fresh regression boots separately.

| Profile | ARM64 | ARM64e | Scheduling boots across both builds | Client launches |
| --- | --- | --- | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 8 | 24 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 8 | 24 |

## Reproduction

With the [paired lab](../../../../../../paired-qemu.md) and the private cache, run from the fork root

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --scheduling
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --scheduling
```

The paired runner includes this mode with `--startup`. The private inventory, per-profile logs and `imports.tsv` are under `$lab/storage-lab/pac-kernel/apple-scheduling`.
