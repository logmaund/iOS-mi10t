# Mach IPC and named services on paired XNU guests

The guest shell starts [a registry](registry.c). The registry sets its own [task bootstrap port](https://github.com/apple-oss-distributions/xnu/blob/main/osfmk/mach/task_special_ports.h) and launches separate processes with fork and exec. The children retrieve the [inherited port](https://github.com/apple-oss-distributions/xnu/blob/main/osfmk/kern/ipc_tt.c) to publish and look up services. All programs and the naming protocol belong to this project.

## One boot

1. A [C service](scale.c) registers `org.darwin.scale`. A [dynamically linked Objective-C worker](worker.h) registers `org.darwin.probe` and tries to publish a different port under the same name. The registry refuses the duplicate.
2. A [client](client.c) checks that `org.darwin.probf` is missing, looks up both real names and releases its registry send right. It calls each provider directly. The probe adds three to 9, the scale service doubles 12 and the client adds 13 to 24 before handing 37 to the probe. The client checks all three results and both provider IDs.
3. The registry waits for the client and worker to exit, drops the worker entry and launches a new client to confirm the name is missing. A fresh worker then publishes the same name and another client repeats the calls while the original scale process stays alive.
4. After the second round the registry also reaps and removes the scale provider and verifies its absence through a final client.

[The transport](ports.h) uses the guest kernel's Mach traps and the two special-port RPC layouts from the local XNU build. [Messages](protocol.h) use one-shot reply rights and five-second timeouts. The sender transfers a send right in a [Mach port descriptor](https://github.com/apple-oss-distributions/xnu/blob/main/osfmk/mach/message.h) when publishing or answering a successful lookup. The client matches reply IDs, names, serials, status and values.

This two-entry registry expects a fixed test sequence among cooperating children. It uses wait4 for cleanup and treats PIDs in the messages as consistency checks. It has no general discovery, access control, automatic crash recovery or Apple launchd/XPC protocol support.

## Verification

Run [the paired suite](../../../../paired-qemu.md) from the fork root. The Mach logs and summary live in `storage-lab/pac-kernel/mach` under the lab. Each boot uses the same ARM64 userland. The archived kernel runs on the CPU proxies and QEMU max. The experimental kernel runs on Cortex-A710 and max. Both profiles use QEMU virt.

On December 13, 2026, Apollo and Bolt each passed all four Mach boots. Every boot completed three successful registrations, two duplicate refusals, six direct replies and three removals before returning to the guest shell. The offline verifier rejected 96 altered transcripts across the eight boots.
