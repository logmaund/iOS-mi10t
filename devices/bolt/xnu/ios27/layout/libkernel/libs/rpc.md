# Asynchronous service calls on the main loop

The `--rpc` test connects the [main-thread event loop](runloop.md) to the project's [XPC-style dictionary channel](../../../xpc/channel.h). The client, supervisor and scale provider are separate XNU processes. A single Mach inbox carries service lookups, replies and a send-once notification. A one-shot timer on the same kqueue supplies the deadline.

## Paired results

Two independent builds with the readiness handshake each passed eight boots on December 14, 2026. Each boot launched three clients. The counts below combine both builds and exclude the initial timing experiment.

| Profile | ARM64 | ARM64e | Boots | Client launches | Late replies ignored | Replacements | Successful job results |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 8 | 24 | 24 | 24 | 72 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 8 | 24 | 24 | 24 | 72 |

Across the two builds, 48 clients handled 432 main-queue callbacks. The supervisor reaped all 96 provider processes. Each job had one final outcome. Jobs 1, 2 and 4 returned results and job 3 timed out.

For each architecture the supervisor, provider, interpreter, four runtime objects, root image and RAM payload matched byte for byte between builds. The input inventory, boot summaries and library records matched. The host rejected 1,260 altered transcripts per build. On private copies for each architecture it also rejected 21 changed files, one altered ARC call and a stale lifecycle object paired with the older archive. The previous event loop passed eight regression boots.

## One client launch

1. The [supervisor](../../supervisor.c) owns a [private service directory](../../rpc_directory.h). The client registers its Mach inbox and signals readiness through its report pipe. Only then does the supervisor begin its bounded lookup wait. This keeps cache mapping time outside the service timeout.
2. The client requests `org.darwin.scale`. The directory starts a provider with fork and exec, checks the publication against the child PID and sends the client a Mach send right. The client submits jobs 1, 2 and 3 without waiting for replies.
3. The [first provider](../../rpc_scale.c) reads all three jobs before replying to 2 and then 1. The [client](rpc_lab.h) verifies the serial, provider PID, call count, result and echoed binary tag. After receiving reply 1, it arms a 15 ms deadline for the remaining job.
4. The timer callback completes job 3 with a timeout and submits job 4. The provider uses the arrival of job 4 as a gate to release reply 3. The client validates that late reply and discards it without completing job 3 again.
5. The provider exits cleanly with job 4 unanswered. XNU delivers a send-once notification. It carries no job serial, so the client requires exactly one job pending. The supervisor confirms exit with `wait4` before accepting the next lookup.
6. The replacement runs the [existing scale implementation](../../../xpc/provider.h) under a new PID. The client resubmits only job 4 with its original tag. The result and shutdown acknowledgement must both report one calculation. The client checks the inbox for extra events, releases its ports and closes the queue. The supervisor reaps both providers.

The first trial exposed a race on both ARM64e `max` profiles. The supervisor's five-second receive window sometimes expired during the cache walk. The readiness handshake fixes the ordering and preserves the five-second bound on directory receives. Each event wait also has a five-second limit.

## Scope

Each guest uses one virtual CPU. The clients overlap during the cache test but run their service scenarios in sequence. The test controls when a late reply arrives and when the first provider exits. Doubling a number is safe to repeat. Arbitrary operations with side effects would need their own replay policy. This uses the project's protocol, supervisor and event loop. Apple libxpc, launchd, Core Foundation and SpringBoard remain outside the test. No physical device is involved.

## Reproduction

Use the [paired lab](../../../../../../paired-qemu.md) and [event loop prerequisites](runloop.md#reproduction). From the local fork root run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --rpc
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --rpc
```

The paired runner includes this test with `--startup`. The private inventory, images and logs are in `$lab/storage-lab/pac-kernel/apple-rpc`.
