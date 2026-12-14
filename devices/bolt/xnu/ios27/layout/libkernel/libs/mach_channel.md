# Mach channels for the project runtime

The iOS 27 build 24A446 import table lists 16 strong references from libxpc to the Mach channel functions in libdispatch. The `--channel` mode adds [project implementations](mach_channel.h) and [a guest client](mach_channel_lab.h) to both interpreters. The cache remains a read-only reference. The code follows the locally available libdispatch-1415.100.11 private header for function signatures and callback reasons. That older header alone cannot establish ABI compatibility with iOS 27.

## What the symbols mean

A symbol is a name a linker uses to find a function or data object. These 16 names refer to user-space functions. XNU supplies the actual port, message and event operations. The leading underscore is the Mach-O spelling for these C functions. The suffix `_f` indicates a function pointer and context instead of a block. The suffix `4libxpc` marks the interface intended for libxpc.

| Symbol | Behavior tested in XNU |
| --- | --- |
| `_dispatch_mach_hooks_install_4libxpc` | Install one version 3 table for inline events, reply queue selection, replies and signal preferences. |
| `_dispatch_mach_create_4libxpc` | Create a disconnected channel with a target queue, callback and context. |
| `_dispatch_mach_connect` | Attach a receive right and a send right, then deliver the connected event. |
| `_dispatch_mach_reconnect` | Return the old send right and retain a check-in message for the new destination. |
| `_dispatch_mach_get_checkin_port` | Return the check-in destination, then the dead-port sentinel after cancellation. |
| `_dispatch_mach_msg_create` | Copy the message or allocate writable storage within the 256-byte project buffer. |
| `_dispatch_mach_msg_get_msg` | Return the underlying message and its buffer size. |
| `_dispatch_mach_send_with_result` | Send an immediate send-once reply and report an unsent message on a canceled channel. |
| `_dispatch_mach_send_with_result_and_wait_for_reply` | Use a private reply port for a synchronous service call and release it. |
| `_dispatch_mach_send_with_result_and_async_reply_4libxpc` | Monitor a caller-supplied port with kqueue. Deliver a reply or a disconnect through the installed hook. |
| `_dispatch_mach_send_barrier` | Order a block and its completion ahead of a later send. |
| `_dispatch_mach_send_barrier_f` | Order a function and context on the same send path. |
| `_dispatch_mach_receive_barrier_f` | Run a callback after the preceding reply callback. |
| `_dispatch_mach_handoff_reply_f` | Pass responsibility for a send-once reply to a later queue item. |
| `_dispatch_mach_handoff_reply` | Pass that same right to a block that sends the reply after its predecessor returns. |
| `_dispatch_mach_cancel` | Disconnect the outstanding waiter, return rights, and deliver one cancellation for two calls. |

## Test sequence

1. The [RPC test](rpc.md) replaces a provider after an unanswered request. The channel takes its own send reference to that replacement. It sends 26 and checks the reply 52, the provider PID, tag, binary payload and call count.
2. The client queues two send barriers and submits 27 while both are pending. It checks for a deferred result, releases its message reference and verifies that no reply is ready. The queue drains the barriers, then sends. The direct hook checks the ordering. The asynchronous reply must contain 54 from the same process before the receive barrier completes.
3. The client switches to an in-task peer with a real Mach port so it can control reply timing. It mutates the original check-in header and releases its message reference. The peer must receive the original check-in before the request. Two separate main-queue turns transfer the reply and consume the send-once right.
4. The peer holds the next reply right while the channel cancels twice. The client must see one waiter disconnect, both channel rights returned, a single cancellation and no extra reply. It releases the outstanding right, checks the kqueue is empty and closes it. The original service must acknowledge shutdown with exactly three calculations, including the earlier RPC job.
5. The build checks each definition against the [real import list](../../frameworks.md) and checks direct branch targets in both linked interpreters. The guest independently reads the names. The interpreter count goes from 29 to 45 matches among 328 libxpc imports. A name match does not establish that Apple's binary can use the implementation.

## Paired results

Two independent builds of the deferred-send test passed on December 14, 2026. Each build ran three clients per boot. For each configuration the two builds produced identical interpreters, RAM disks, import inventories and measured log lines.

| Profile | ARM64 | ARM64e | Boots across both builds | Client launches |
| --- | --- | --- | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 8 | 24 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 8 | 24 |

The controls rejected 1,452 altered transcripts per build. A separate Mac check removed each of the 16 definitions or its branch targets in turn from the tool output for each interpreter. All 64 omissions were rejected. The results cover QEMU virtual hardware.

The subsequent [queue and source workload](queue_sources.md) adds a four-request channel, worker-queue callbacks and ordered source cancellation. The limits below describe `--channel`.

## Scope and reproduction

The adapter runs on a single serialized main lane, with a single asynchronous waiter, copied simple messages, default send options and bounded waits. Drain queued sends and send barriers before reconnecting, canceling or making a synchronous call. The cancellation test covers a request already delivered to the peer. Other targets, concurrent senders, vouchers, descriptor transfer, alternative destructors, kernel priority handoff and signal delivery remain untested or unsupported. Only project clients and providers execute this path. Neither Apple libxpc nor SpringBoard executes.

Use the [paired lab](../../../../../../paired-qemu.md) and the private 24A446 cache. From the fork root run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --channel
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --channel
```

The paired runner also includes this workload with `--startup`. The logs and comparison report are in `$lab/storage-lab/pac-kernel/apple-mach-channel`.
