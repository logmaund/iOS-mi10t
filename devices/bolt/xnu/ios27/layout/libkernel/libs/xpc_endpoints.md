# Anonymous endpoints, named service recovery and typed callbacks

The `--xpc-endpoints` test extends [typed XPC values](xpc_values.md) on the Bolt and Apollo QEMU profiles. The [client](xpc_endpoints_lab.h), [directory](../../rpc_directory.h) and [service](../../rpc_scale.c) run in separate guest processes. Each client exercises the original two providers, then starts two more through the same private directory.

## Anonymous listener

The client creates one [listener](xpc_endpoints.h). An endpoint holds a Mach send right to its inbox. The listener accepts a local peer and a peer from the first additional provider. For each handshake, the two sides exchange send rights to their private receive ports. The listener handler retains the new connection and installs a message handler on it.

The local peer and the accepted connection exchange dictionaries in both directions. The service receives the same endpoint in a Mach descriptor, opens its own connection and sends a callback to the client. Only the [channel protocol](../../endpoint_wire.h) carries rights. The typed value decoder rejects endpoints represented as inline bytes. After both peers and the listener are canceled, a saved endpoint must fail to create another connection.

Each dictionary carries an array inside a nested job, a UUID and a signed nanosecond timestamp. The client checks all 16 UUID bytes, including embedded zeroes, after changing the caller's original byte array. It exercises dates of −1, the minimum and maximum signed 64-bit values and two additional timestamps on either side of the Unix epoch. The [parser controls](../../value_controls.c) independently reject short dates, truncated UUIDs and inline endpoint tags.

## Named service recovery

1. The client creates a named connection to the scale service. Its first call returns −14 for −7 and preserves the date and UUID.
2. The provider exits on the next call while holding the send-once reply right. The client receives the Mach notification, reports one interruption and performs one directory lookup. The in-flight call returns without a result.
3. The supervisor waits for the old process to exit before launching a replacement. The same connection must now report a different PID and complete the next call.
4. On shutdown the replacement checks that it received exactly one typed request. Replaying the abandoned request would fail this check. The supervisor checks all exit statuses and reports 12 providers reaped across three clients per boot.

This is a bounded recovery test for an abandoned reply from one registered service. Anonymous endpoints do not perform name lookup. The test explicitly queues one receive at a time. It does not cover an idle service disappearing, repeated lookup failures, general launchd discovery or arbitrary listener traffic. PIDs supplied by the cooperating test peers identify test outcomes only.

## iOS 27 comparison

The 24A446 import inventory adds nine Core Foundation matches across UUIDs, dates, connection creation, endpoint creation, queue selection and one-way messaging. Each interpreter matches 128 of 885 Core Foundation imports and 84 of 328 libxpc imports. The project runs its own protocol over XNU. This test does not load Apple's XPC implementation or SpringBoard.

## Paired results

On December 14, 2026, two independent builds produced identical interpreters, provider and supervisor binaries, root and RAM images, import inventories and measured library output. Each build rejected 1,812 altered transcripts. The host also rejected 27 missing definitions, omitted calls or weakened imports per interpreter in a separate check. The preceding XPC values workload passed eight fresh regression boots.

| Profile | ARM64 | ARM64e | Boots | Remote callbacks | Named reconnects | Providers reaped |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 8 | 24 | 24 | 96 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 8 | 24 | 24 | 96 |

## Reproduction

From the fork root with the [paired setup](../../../../../../paired-qemu.md) and private read-only inputs available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --xpc-endpoints
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --xpc-endpoints
```

The paired runner includes the workload with `--startup`. Guest logs, input hashes and the import comparison stay under `$lab/storage-lab/pac-kernel/apple-xpc-endpoints`.
