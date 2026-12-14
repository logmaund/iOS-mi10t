# Dispatch data and asynchronous reads

The `--data` workload extends [queue scheduling](scheduling.md). Both project interpreters run the same [guest checks](data_lab.h) on Bolt and Apollo.

## Buffer ownership

[The adapter](dispatch_data.h) supports a caller-filled allocation, a copy that survives mutation of the input and a borrowed buffer with a copied destructor block. Concatenation holds references to the leaves in order. It copies no payload bytes. The guest releases the inputs, checks that the block visitor can stop after two pieces and checks offsets and content across all three with the function visitor.

Two XNU pthread workers rendezvous before requesting a contiguous view. The first successful publication supplies a read-only mapping to both. Each map has its own reference to the same leaf. Releasing the original composite schedules cleanup of the borrowed input exactly once, even while a mapped view remains usable. The test holds the cleanup queue suspended to check the ordering, then verifies that the last map release removes the pages. A separate case exercises the default worker queue.

## XNU memory entry

A snapshot copies just the requested bytes into zero-filled anonymous pages. The guest requests a read-only Mach memory entry from its own task and removes the temporary pages. It changes one byte in the original allocation, drops that allocation, maps the entry back into the task and releases the port. It checks the original 16,397 bytes, the zero padding to 32,768 bytes, denial of write access and eventual removal of both pages. This exercises the guest kernel's memory object interface within one process. The [XPC data test](xpc_data.md) passes the right to another process.

## Asynchronous delivery

An internal serial worker reads the guest's own `/sbin/launchd` file, encounters EOF on the next request and gets `EBADF` on an invalid descriptor. The destination queue stays suspended until the reads finish and the descriptor is closed. It then delivers each callback in order. The first callback retains its buffer for the main queue, which verifies the Mach-O magic after the callbacks return.

The adapter supports one read per request on regular files or already-ready descriptors. The limit is 1 MiB per data object and 64 regions. A request for `SIZE_MAX` reads at most 1 MiB. Blocking streams, readiness monitoring, cancellation and a general dispatch I/O channel are outside this test. A caller filling an allocation must finish writing before sharing it. The transform supports raw bytes and strict Base64, including both padding lengths and rejection of noncanonical trailing bits.

## iOS 27 build 24A446 comparison

The host checks strong libxpc imports against linked definitions and direct call sites for ten dispatch data functions and `dispatch_read`. It also checks the empty object and two format constants. Removing definitions, removing call sites or weakening imports led to 39 rejections per interpreter in a separate host check.

The guest independently counts matching names in the read-only cache and project interpreter. The libxpc count rose from 70 to 84 of 328. Core Foundation rose from 65 to 67 of 885 through the two data creation functions. Matching names alone do not demonstrate ABI compatibility. The clients use the project's dispatch data implementation. Apple libxpc, Core Foundation and SpringBoard remain unexecuted here.

## Paired results

Two independent builds on December 14, 2026 produced identical interpreter binaries, root images, RAM packages, import inventories and measured guest output. Each build rejected 1,620 altered transcripts. Eight fresh boots of the earlier scheduling workload also passed separately.

| Profile | ARM64 | ARM64e | Data boots across both builds | Client launches |
| --- | --- | --- | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 8 | 24 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 8 | 24 |

## Reproduction

From the fork root with the [paired lab](../../../../../../paired-qemu.md) and private inputs available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --data
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --data
```

The paired runner includes this workload with `--startup`. Per-profile logs, hashes and the import comparison stay under `$lab/storage-lab/pac-kernel/apple-data`.
