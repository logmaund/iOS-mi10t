# Concurrent clients and dependency recovery

Each guest runs three batches through a [manager](manager.c) using the [project dictionary protocol](../xpc/README.md). Each batch starts two [client processes](client.c). Each client posts requests 1 and 2 to the same directory before receiving either reply. The manager requires four distinct process and serial pairs before it starts work. It delivers reply 2 first to each client. Both clients verify their own tags, results or errors before exiting.

The Objective-C worker depends on scale. The manager rejects a dependency cycle and an absent dependency before launching anything. For each batch it starts scale first, waits for publication, starts the Objective-C worker and checks that scale cannot be retired while the dependent worker is live. The result of doubling each input becomes the input to the Objective-C method that adds three. Shutdown proceeds in reverse order.

## Failure cases

The [test scale process](scale.c) sends itself SIGTERM inside the guest after returning its first result and taking the other three requests. Each provider call has a separate reply port. The [transport](async.h) distinguishes a normal reply from a [Mach send-once notification](https://github.com/apple-oss-distributions/xnu/blob/main/osfmk/mach/notify.h). The manager also confirms the child and termination signal with wait4 before restarting it. A timeout fails the test.

| Batch | Expected outcome per boot |
| --- | --- |
| One worker death | Keep the completed result and retry three unanswered calls. The Objective-C worker keeps its PID and processes four jobs. |
| Replacement also dies | Stop after one restart. Return a tagged dependency error for each request. The Objective-C worker processes zero jobs. |
| Fresh batch | Process all four jobs through both services and retire both cleanly. |

These tests use one virtual CPU, a fixed batch size, synchronous service registration and asynchronous client and provider messages. The provider calls are pure arithmetic. Replaying a request that has side effects would need a way to detect prior completion. The test covers controlled worker termination during a batch. General crash handling, recovery from failed startup and Apple libxpc compatibility remain open.

## Run and verify

Use the [paired suite](../../../../paired-qemu.md). Each profile runs the archived kernel with its CPU proxy and QEMU max, plus the experimental kernel with Cortex-A710 and max. The APFS RAM disk is identical across the eight boots. The local lab stores images, logs and a summary under `storage-lab/pac-kernel/async-ipc`. The offline verifier checks the binaries, kernel, RAM disk, profile geometry, startup and exit transcript, expected terminations and return to the guest shell.

On December 14, 2026, all four boots per profile passed. The host rejected 112 altered transcripts and revalidated the earlier 48 saved runs.
