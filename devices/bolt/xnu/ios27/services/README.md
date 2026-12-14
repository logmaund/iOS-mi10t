# Supervising an Objective-C service on XNU

The guest test shell launches only [the supervisor](supervisor.c). It forks, passes two private pipe descriptors through exec and starts a [worker](worker.h) built from the [Objective-C client](../arm64-objc/client.m). Each new worker loads the project class library through the project linker. The guest runs our own ARM64 programs throughout. Apple's launchd, XPC, Mach service registration and iOS frameworks remain untested.

The supervisor watches replies and child exits in separate kqueues so it can handle either event order. It checks each reply's PID, sequence and value, requires EOF after the last reply and compares the child exit status reported by [XNU process events](https://github.com/apple-oss-distributions/xnu/blob/main/bsd/sys/event.h) with wait4. Each event wait has a five-second timeout.

| Scenario | Observed result in each boot |
| --- | --- |
| Temporary error | The first worker returns 75. A new worker gets the original job with the attempt number incremented. |
| Two dependent requests | The replacement worker sends 12 for input 9. The parent adds 25 and gets 40 for input 37 from that same PID. |
| Invalid operation | One worker returns 64 with no reply or retry. |
| Repeated failure | Two workers each return 75. The parent stops after one retry. |

The request controls failure injection. All five exits are intentional. The supervisor exits with zero and the guest returns to the shell. The protocol is a fixed-size local test with one outstanding request per worker.

## Paired verification

Run [the paired suite](../../../../paired-qemu.md) from the fork root. The service cases use the same APFS RAM disk for all eight boots. Each profile runs the archived ARM64 kernel on its CPU proxy and QEMU max, then the experimental kernel on Cortex-A710 and max. The service executable stays ARM64 in every case.

On December 13, 2026, Apollo and Bolt each passed four service boots. The host separately rejected eight altered transcripts per boot. The verifier checks the two kernels against the local archives, the RAM disk contents, the paired loader payloads, guest memory and display profiles, and the ordered transcript. The local files are under `storage-lab/pac-kernel/services` in the lab directory. These runs used QEMU virt only.
