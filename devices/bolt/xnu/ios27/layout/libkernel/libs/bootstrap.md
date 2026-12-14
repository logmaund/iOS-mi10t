# Bootstrap service registration and worker lifetime

The `--bootstrap` workload extends the [fileport and deferred reply tests](xpc_transfer.md). A guest supervisor runs a private directory. An interpreter client publishes a callback, queues work and asks the supervisor to start a separate worker. Each client gets a fresh namespace.

## What happens before the worker starts

1. The [directory](../../bootstrap_directory.h) creates two Mach ports. It reserves one inbox for the client and one for the worker. It keeps a send right for each.
2. The [client](bootstrap_lab.h) verifies that its callback name is absent. It checks in for its own inbox and registers a send right to that inbox under the callback name. Duplicate registration returns name-in-use. A second check-in returns service-active. The client also checks that it cannot take the worker's inbox.
3. The client looks up the worker's service and sends two jobs to that port. Each has a separate send-once reply right. The supervisor receives an explicit start request only after both sends complete.
4. The [worker](../../bootstrap_service.h) checks in. The supervisor transfers the existing receive right, preserving the queue. The worker reads both jobs, looks up the callback and reports its live job count to the client. The client verifies the new process ID.

The [wire checks](../../bootstrap_wire.h) distinguish send descriptors from moved receive descriptors. A client cannot use an inline port number in place of either right.

## Shutdown and cleanup

The worker creates one transaction per job and retains an extra reference to the first. A drain request closes admission. A third job is refused with both original jobs still pending. Job 2 finishes first. The same worker answers a separate status request with one job still live. After replying to job 1, it verifies that releasing the first reference alone cannot allow exit. The last release brings the count to zero.

The supervisor checks the worker's exit status with `wait4`, releases its send right and removes the service. A new lookup must return unknown-service. A fresh bootstrap dictionary must show the change without altering the earlier snapshot. The client releases its transaction and the directory drops both remaining rights.

## Scope and iOS 27 comparison

The [project API](../../bootstrap_api.h) supports three service names, 23-byte names at most, zero lookup and registration flags, and no target PID. The transaction pool allows four live jobs per process with one event-loop owner. Shutdown is cooperative. PIDs in the private protocol identify cooperating test processes. They do not establish authenticated caller identity.

The register and lookup signatures follow [Apple's bootstrap header](https://github.com/apple-oss-distributions/launchd/blob/main/liblaunch/bootstrap_priv.h). The no-argument bootstrap copy declaration follows [WebKit's XPC interface](https://github.com/WebKit/WebKit/blob/main/Source/WTF/wtf/spi/darwin/XPCSPI.h). The snapshot contains only the project's three service availability flags. Its contents and the transaction objects are specific to this runtime.

For the private 24A446 inputs both interpreters gained six names from Core Foundation's libxpc imports. The count rose from 85 to 91 of 103. Across all providers Core Foundation matches 158 of 885 names. The libxpc import count remains 84 of 328. The tests check definitions, call sites and project behavior. They do not demonstrate binary compatibility with Apple userland or a SpringBoard launch.

## Shared dependencies

For each interpreter, intersecting the missing strong imports of Core Foundation and libxpc by provider and symbol gives the same 130 names. Both lists include memory and string operations such as `_memcpy`, `_memmove`, `_memcmp`, `_strlen` and `_strncmp`. These are candidates for shared runtime work. A missing exported name can still have an internal helper or a definition in a separate test fixture.

To reproduce the comparison from `imports.tsv`, select strong rows where the interpreter column lacks `dyld`. Group by provider and symbol and keep groups that include both images. Repeat for the other interpreter. The measurement concerns the two interpreter binaries only.

## Paired results

On December 14, 2026, both builds produced identical interpreters, provider and supervisor binaries, root images, RAM disks, import inventories and measured library output. Each boot launched three clients. Each client started four existing providers and one bootstrap worker. The supervisor verified all 15 exits before closing the directory.

| Profile | Architecture | CPU | Boots passed | New workers reaped | Queued jobs completed | Late jobs refused |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| Bolt | ARM64 | Cortex-A55 | 2/2 | 6 | 12 | 6 |
| Bolt | ARM64 | max | 2/2 | 6 | 12 | 6 |
| Apollo | ARM64 | Cortex-A76 | 2/2 | 6 | 12 | 6 |
| Apollo | ARM64 | max | 2/2 | 6 | 12 | 6 |
| Bolt | ARM64e | Cortex-A710 | 2/2 | 6 | 12 | 6 |
| Bolt | ARM64e | max | 2/2 | 6 | 12 | 6 |
| Apollo | ARM64e | Cortex-A710 | 2/2 | 6 | 12 | 6 |
| Apollo | ARM64e | max | 2/2 | 6 | 12 | 6 |

The previous transfer workload passed eight fresh regression boots. The host rejected 2,028 altered transcripts per build and detected 78 missing imports, definitions or call sites per interpreter. The [host controls](../../bootstrap_controls.c) cover malformed receive descriptors, name limits, transaction capacity, retained references and rejected work during shutdown.

## Reproduction

From the fork root with the [paired setup](../../../../../../paired-qemu.md) and private inputs available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --bootstrap
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --bootstrap
```

The paired runner includes this workload with `--startup`. Guest logs, input hashes and import tables stay under `$lab/storage-lab/pac-kernel/apple-bootstrap`.
