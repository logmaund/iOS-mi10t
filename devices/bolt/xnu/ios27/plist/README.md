# Persistent policy volumes and launchd-style startup

The guest reads three XML property lists from a separate 4 MiB APFS volume on every boot. The [runner](test_plist.py) builds one reusable volume per [configuration](jobs), attaches it read-only through virtio and enables the guest disk driver only for this suite. The guest mounts `/dev/rvblk0` at `/mnt`. The kernel, RAM root, virtual loader and worker binaries stay identical when switching between policy volumes for a given kernel and phone profile.

The Mac stores each volume in `storage-lab/pac-kernel/plist` under the lab. The configuration survives VM shutdown. Guest runtime state such as PIDs and restart counts is ephemeral. Edits are made to the project plist files on the Mac. A new configuration gets its own volume on the next build. The guest cannot write changes back to the disk.

## Startup and lookup

The project manager implements a subset of the concepts in Apple's [Creating Launch Daemons and Agents](https://developer.apple.com/library/archive/documentation/MacOSX/Conceptual/BPSystemStartup/Chapters/CreatingLaunchdJobs.html). It uses the existing project Mach service handshake and typed messages. It runs as a test child of the guest shell. Apple launchd and libxpc are outside this test.

| Policy | Primary volume | Alternate volume |
| --- | --- | --- |
| Objective-C probe | KeepAlive starts it and restores it after termination, before lookup | First lookup starts it |
| Scale service | First lookup starts it | RunAtLoad starts it once. After termination it waits for lookup |
| Disabled entry | No startup or lookup, even with both startup flags set | Same |

The manager sends a controlled termination signal to the startup worker and observes its exit with wait4. It applies the policy once, then starts a separate client. The client checks that the disabled service is unavailable and calls both enabled providers, verifying results of 12 and 18. Explicit shutdown suppresses restarts. Continuous supervision, restart throttling and writable guest overrides are untested.

## Format and checks

The [guest reader](plist.h) accepts the XML format used in the fixtures. It supports Label, a one-element ProgramArguments array, one true MachServices entry and boolean Disabled, RunAtLoad and KeepAlive values. It accepts only the two guest programs in this experiment. The reader uses fixed paths, a 2 KiB file limit and bounded ASCII identifiers. It rejects duplicate fields, unknown keys, invalid types, incomplete input, trailing content and conflicting service names or labels. It does not support binary plists, arbitrary XML, entities or nested policy expressions.

Run the [paired suite](../../../../paired-qemu.md) to build the disks and boot both profiles. The host reads the source plists using Python plistlib. The guest independently parses the files and prints a catalog fingerprint. The [offline checks](controls.py) require both disk hashes, the matching guest fingerprints, identical per-profile EFI hashes across policy swaps, the expected process sequence and a return to the shell.

On December 14, 2026, Apollo and Bolt each passed eight policy boots across the archived and experimental kernels. On the Mac, plutil validated all six input files, the verifier rejected 192 altered transcripts and the prior 56 boot records passed offline revalidation.
