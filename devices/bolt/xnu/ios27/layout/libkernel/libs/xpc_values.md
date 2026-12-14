# Typed XPC values and service connections

The `--xpc-values` workload extends the [cross-process data test](xpc_data.md). Two separately executed guest processes exchange typed dictionaries over Mach. The client uses the scale service that the supervisor started on demand and replaced during the [RPC test](rpc.md).

## A round trip

The [client](xpc_values_lab.h) sends a dictionary with a nested `job` dictionary and an `args` array. The service doubles the first signed argument and leaves the other values intact. The client checks the numeric types, a copied UTF-8 string containing a snowman, a Boolean, a fractional double, the smallest signed 64-bit value and the largest unsigned 64-bit value. It also checks wrong-type getters, array replacement, dictionary traversal, stopping an array visitor early and rejection of a cycle.

The [connection](xpc_connection.h) resolves only the registered scale name. Activation takes a separate send reference to the supervisor-provided port. Repeated activation is harmless. Every transaction uses a new reply port, a serial number and the expected provider PID. The connection uses a serial worker queue with a separate queue for asynchronous replies.

| Step | Required outcome |
| --- | --- |
| Before activation | Unknown names and premature synchronous sends fail |
| Invalid requests | Duplicate keys, a truncated integer, invalid UTF-8, excessive depth and a doubling overflow are rejected |
| Synchronous request | The same process returns −42 for −21 |
| Two queued requests | Changing the first input from −21 to 39 and releasing the graph before transport resumes still yields −42 then 78 |
| Shutdown | One barrier and one cancellation event occur while replies are held. Both replies then finish before the context finalizer runs once |

## Boundaries

[Objects](xpc_values.h) use single-writer collections and reference-counted values. The [wire format](../../value_wire.h) allows six levels, 32 nodes, eight children per container, 16-byte keys and 100 bytes per encoded tree. The guest validates the entire tree before constructing objects. A [host test](../../value_controls.c) independently checks the parser, including every shortened prefix of a valid message and the exact byte limit. Larger byte buffers use the previous separate memory-entry protocol.

The project supports one named service, zero connection flags, owner-thread submissions and a serial request queue. Each async submission captures the encoded tree immediately. Cancellation drains accepted work and reports a project dictionary event. The [endpoint workload](xpc_endpoints.md) adds anonymous listeners and named service recovery. Both workloads use a project wire format and a private directory. It runs project clients and a project service on XNU.

## iOS 27 comparison

Both interpreters match 119 of 885 Core Foundation import names, up from 79. The 40 new matches cover nine scalar and string functions, nine array operations, eleven dictionary operations and eleven connection operations. The unsigned scalar constructor and getter are local helpers. Core Foundation imports the unsigned array and dictionary operations directly in build 24A446. The libxpc import count stays at 84 of 328. These counts do not establish ABI compatibility or execution of Apple frameworks.

## Paired results

Two independent builds on December 14, 2026 produced identical interpreters, providers, root and RAM images, import inventories and measured library output. Each build rejected 1,740 altered transcripts. Removing individual definitions, removing calls and weakening imports produced 120 rejections per interpreter in a separate host check. The previous XPC data workload also passed eight fresh regression boots.

| Profile | ARM64 | ARM64e | Boots | Clients | Valid replies | Rejected requests |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 8 | 24 | 72 | 120 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 8 | 24 | 72 | 120 |

## Reproduction

From the fork root with the [paired lab](../../../../../../paired-qemu.md) and local read-only 24A446 inputs available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --xpc-values
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --xpc-values
```

The paired runner includes this mode with `--startup`. The private logs, hashes and import report stay under `$lab/storage-lab/pac-kernel/apple-xpc-values`.
