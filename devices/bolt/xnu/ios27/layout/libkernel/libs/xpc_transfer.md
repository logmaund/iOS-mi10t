# XPC connection errors, fileports and deferred replies

The `--xpc-transfer` workload extends [object copying and one-shot replies](xpc_objects.md) in the project's XNU guests. It uses a [separate requester process](../../transfer_provider.h), an [anonymous listener](xpc_transfer_lab.h) and two serial queues.

## Connection events

The named provider exits while holding a reply right. The client receives an interruption object through its event handler and as the result of that synchronous call. The next request succeeds on a replacement provider with a different PID. The provider's request count checks that the abandoned call was never replayed.

Canceling the same connection twice delivers one invalidation. A synchronous send after cancellation returns the invalidation object without contacting the provider. A separate peer sends an explicit shutdown notice while two replies are outstanding. This exercises the termination-imminent event and allows pending replies to finish. The project generates this notice for the test. It has no system-wide shutdown monitor.

All three errors have distinct identities and share the error type. The inline value parser rejects both error and descriptor tags. The guest does not treat an ordinary value dictionary as a connection event.

## File ownership and queue handoff

1. The requester opens the guest's `/sbin/launchd` read-only and creates a Mach fileport. It closes the original descriptor, sends two requests with separate send-once rights and drops its local fileport right.
2. The listener schedules both handoffs on a suspended worker queue. It rejects duplicate handoffs and immediate attempts to create a reply on the original queue. The worker starts only after the listener has received the shutdown notice and finished both callbacks.
3. The worker duplicates the file from a request and a copy of that request. The two descriptors must be distinct. One reads the four-byte Mach-O magic and closes. The other reads the ARM64 CPU type at offset four. The worker puts that file in a reply, closes the second descriptor and queues the send. A malformed reply with an extra field fails without consuming the right. A second valid send also fails after the first succeeds.
4. The requester converts the returned port to a descriptor and compares 16 bytes with an independent read at offset eight. The second handoff intentionally returns without replying. Its requester must receive `MACH_NOTIFY_SEND_ONCE` while the listener still retains the request dictionary.

The [implementation](xpc_transfer.h) supports one file under the key `file` in a dedicated message format. Generic typed trees cannot carry fileports. Handoff moves responsibility to a serial queue in the receiving process. The [Darling private header](https://github.com/darlinghq/darling-libxpc/blob/master/include/xpc/private.h) supplied a reference for the handoff function signature. The ownership rules here are the project's tested behavior.

## iOS 27 comparison

Each interpreter matches 85 of the 103 names that Core Foundation imports from libxpc in 24A446, up from 78. The seven additions cover the error type, three error objects, two file descriptor functions and handoff. The local file descriptor type is checked separately. Across all providers Core Foundation matches 152 of 885 names. The libxpc import inventory stays at 84 of 328.

Name matches do not measure binary compatibility. These tests run the project's XPC code and private protocol. They do not execute Apple's libxpc, Core Foundation or SpringBoard.

## Paired results

On December 14, 2026, two builds produced identical interpreters, provider and supervisor binaries, root images, RAM disks, import tables and measured library output. The table counts both builds. Three clients per boot each ran one transfer, one intentionally abandoned handoff and one recovery after a provider exit.

| Profile | Architecture | CPU | Boots passed | File round trips | Abandoned handoffs observed | Reconnects |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| Bolt | ARM64 | Cortex-A55 | 2/2 | 6 | 6 | 6 |
| Bolt | ARM64 | max | 2/2 | 6 | 6 | 6 |
| Apollo | ARM64 | Cortex-A76 | 2/2 | 6 | 6 | 6 |
| Apollo | ARM64 | max | 2/2 | 6 | 6 | 6 |
| Bolt | ARM64e | Cortex-A710 | 2/2 | 6 | 6 | 6 |
| Bolt | ARM64e | max | 2/2 | 6 | 6 | 6 |
| Apollo | ARM64e | Cortex-A710 | 2/2 | 6 | 6 | 6 |
| Apollo | ARM64e | max | 2/2 | 6 | 6 | 6 |

The previous object workload passed eight fresh regression boots. The host verifier rejected 1,956 altered transcripts per transfer build and detected 60 missing imports, definitions or call sites per interpreter. The physical phones were not tested.

## Reproduction

From the fork root with the [paired setup](../../../../../../paired-qemu.md) and private inputs available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --xpc-transfer
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --xpc-transfer
```

The paired runner includes this workload with `--startup`. Guest logs, input hashes and the import comparison stay under `$lab/storage-lab/pac-kernel/apple-xpc-transfer`.
