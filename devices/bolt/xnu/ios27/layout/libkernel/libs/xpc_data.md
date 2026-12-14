# Passing XPC data between XNU processes

The `--xpc-data` workload extends [dispatch data](dispatch_data.md) and the [asynchronous service test](rpc.md). A client and a separately executed scale service exchange bytes through the project's Mach dictionary channel. They use XNU's task, port and VM interfaces. Both processes run in the same guest.

## Ownership and transport

The [data adapter](xpc_data.h) implements data creation from a copy or a retained dispatch buffer. A dictionary retains its values, and a getter borrows its result. The [client](xpc_data_lab.h) checks replacement, assigning the same value again, deleting a key and retaining a value beyond its dictionary's lifetime. Each dictionary has one writer, up to eight data values and keys up to 16 bytes. The wire extension carries a single value named `blob`.

| Payload | Representation | Checks |
| --- | --- | --- |
| 0 and 48 bytes | Inline dictionary field | Empty data, copy independence and exact end of the inline range |
| 49 bytes | One read-only Mach memory entry | Transition to mapped delivery and one-page cleanup |
| 16,397 bytes | One read-only entry backed by two 16 KiB pages | Every byte, zero padding, read-only access and two-page cleanup |

The 48-byte threshold and 1 MiB maximum are project choices. The sender hashes the leaves of a composite directly and snapshots them once into dedicated pages. It checks that it did not also create a contiguous cache. This is a copy at the sender. The receiver maps the entry directly.

1. The client sends a length, a checksum and either inline bytes or a memory entry. Each offer has a separate reply port.
2. The client releases its dictionary, dispatch buffers and local send right. For mapped requests it checks that the first leaf's pages are gone. It then sends a second message on the same FIFO with the offer serial.
3. The [provider](../../data_provider.h) waits for that second message before mapping the entry. It checks the shape and bounds, tests that adding write access fails, reads the bytes, checks the zero tail and unmaps the pages. It moves the right back in the reply. The checksum is a consistency check only.
4. A worker verifies the reply serial and provider PID, maps the entry and drops the received right. The main queue checks the byte pattern using a retained dictionary. The last release schedules the unmap on the worker queue. The client drains the queue and checks that the pages are gone.

The protocol allows one outstanding offer per private service. The guest sends an excessive length, omits a required descriptor, changes a checksum and mismatches a release serial. Each must receive its own error with no returned right. The same service must then complete the two-page transfer and the ordinary stop exchange.

## iOS 27 comparison

The host checks twelve strong Core Foundation imports from libxpc in the private 24A446 inventory against definitions and direct call sites in each interpreter. The functions cover retain and release, four data operations and six dictionary operations. Both guest interpreters report 79 of 885 Core Foundation names, up from 67. The libxpc import count remains 84 of 328. These counts measure name matches. The wire protocol and objects are project implementations. The test does not execute Apple's libxpc, Core Foundation or SpringBoard.

## Paired results

On December 14, 2026, two independent builds produced identical interpreter and provider binaries, root and RAM images, import reports and measured library output. Each rejected 1,668 altered transcripts. A separate host check removed definitions, removed direct call targets and weakened imports one at a time. Each interpreter rejected all 36 changes. The earlier dispatch data workload passed eight fresh regression boots.

| Profile | ARM64 | ARM64e | Boots | Clients | Valid round trips | Rejections |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 8 | 24 | 96 | 96 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 8 | 24 | 96 | 96 |

## Reproduction

From the fork root with the [paired lab](../../../../../../paired-qemu.md) and the local read-only cache available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --xpc-data
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --xpc-data
```

The paired runner includes the workload with `--startup`. It saves guest logs, hashes and the import comparison under `$lab/storage-lab/pac-kernel/apple-xpc-data`.
