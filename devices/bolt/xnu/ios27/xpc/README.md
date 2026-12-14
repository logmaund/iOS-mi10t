# XPC-style dictionaries and service startup on demand

The guest launches a [manager](manager.c) and one [client](client.c). The client enumerates the manager’s two-entry catalog by index. Each result gives the name, operation, running state, PID and launch count. The client selects a provider by operation and uses the discovered name for requests. The catalog fixes the executable paths inside the guest.

A valid job for an idle service causes the manager to fork and exec the selected program. The manager holds the request until the program publishes its endpoint over the [private Mach protocol](../mach/README.md). It then forwards the job and returns both the result and a Mach send right. The client can send further jobs directly to the worker or through the manager. Subsequent requests to a running service reuse its process. Explicit retirement stops that worker, waits for exit and releases its endpoint. The catalog entry remains available.

## Message format

[The dictionary codec](dictionary.h) supports up to eight fields in 128 bytes. Each field stores a one-byte key length, type and value length followed by the key and value. Keys are unique, printable ASCII strings of 1–16 bytes. Values are printable ASCII text, little-endian unsigned 64-bit integers, booleans or binary data. [The Mach envelope](channel.h) carries a version, request serial, field count and payload length. Replies echo the request serial.

This is a project protocol inspired by XPC. It uses our own programs and linker. It has no Apple libxpc wire compatibility, launchd integration or iOS framework support. This manager handles one outstanding client request. The separate [asynchronous suite](../async-ipc/README.md) tests concurrent batches and controlled worker termination. Recovery from a failed launch remains untested.

## Guest checks

The [reference encoding test](check_dictionary.h) checks all four types against fixed bytes, fills the dictionary to capacity and rejects duplicate keys, invalid boolean and integer encodings, count mismatches and truncated input. The guest then verifies that listing the catalog, requesting an unknown service and passing text for a numeric argument leave both services idle.

| Job | Route | Input → result | Observation |
| --- | --- | --- | --- |
| 1 | Manager → Objective-C | 9 → 12 | First worker starts. Scale remains idle. |
| 2 | Direct → Objective-C | 12 → 15 | Same PID after a rejected wrong-type request. |
| 3 | Manager → Objective-C | 15 → 18 | Same PID and third successful call. |
| 4 | Manager → scale | 18 → 36 | Second service starts. |
| 5 | Direct → scale | 36 → 72 | Scale stays alive after Objective-C retirement. |
| 6 | Manager → Objective-C | 72 → 75 | New PID and first call in the new process. |

Each result must echo a high-bit 64-bit tag and binary data containing zero bytes. The client checks the service PID and call counter and verifies both entries are idle after shutdown. The manager checks three total worker launches before returning to the guest shell.

Run the [paired suite](../../../../paired-qemu.md) from the fork root. The XPC-style suite uses one ARM64 RAM disk across the archived and experimental kernels. It runs both phone profiles on the archived kernel with their CPU proxies and QEMU max, then both on the experimental kernel with Cortex-A710 and max. Logs and the boot summary are in `storage-lab/pac-kernel/xpc` under the local lab.

On December 14, 2026, each profile passed four new boots. The host independently rejected 96 altered transcripts across those eight runs. The earlier 40 boot records were rechecked offline.
