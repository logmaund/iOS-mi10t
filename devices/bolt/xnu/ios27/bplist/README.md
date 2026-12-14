# Binary launch policies and saved overrides

The guest [manager](manager.c) reads two binary job files plus a disabled-state dictionary from a read-only APFS volume. Its [bplist00 reader](binary.h) handles the project schema, including ASCII names, booleans, small integers, dictionaries and a single-element argument array. It expects ascending object offsets, up to 64 objects and 2 KiB per input. It checks the job label and program against the two project services.

The jobs use a subset of the [launchd plist keys](https://github.com/apple-oss-distributions/launchd/blob/main/man/launchd.plist.5). The probe uses Program, the scale service uses ProgramArguments, and each supplies MachServices, Disabled, RunAtLoad, KeepAlive with SuccessfulExit set to false, and ThrottleInterval. After a controlled SIGTERM to the active guest worker, the manager waits for the rest of the configured interval before relaunching. It records guest time from the original launch to the restart decision. A successful worker exit leaves the service stopped.

| Cold boot | Active job | Minimum interval | Client result |
| --- | --- | ---: | ---: |
| Save | Objective-C probe | 1 second | 12 |
| Reload | Scale | 2 seconds | 18 |

## Where the override lives

1. The guest client checks both lookups and requests a change for the next boot. The manager writes a binary disabled-state dictionary to `/tmp/disabled.plist` on guest RAMFS, closes it, reads it back and checks the decoded flags.
2. The manager emits those bytes as one serial record. The [Mac runner](test_binary.py) requires all eight save boots to pass and agree on the exact two-entry dictionary. It commits only that record to the test-owned `disabled.plist` using a temporary file and atomic replacement.
3. The runner copies the saved bytes and the unchanged two job files onto a second APFS image. Eight fresh QEMU guests load this image. The checks compare their reported bytes against the saved file, require a different active service and verify each profile's loader stayed identical.

The Mac provides persistence between boots. No guest writes reach an APFS disk. A full suite run starts from the empty override and repeats the handoff. This is a fixed test of the project service manager. It does not run Apple launchd or provide general binary plist compatibility.

## Verification

Run the [paired suite](../../../../paired-qemu.md). Its local output lives under `storage-lab/pac-kernel/bplist` in the lab. The offline checks use the Mac's plutil to independently decode both job files and the guest override. They also verify disk and kernel identity, restart timing, the exact transcript, and preservation of the last good override when records are missing, inconsistent or unexpected.

On December 14, 2026, both profiles passed eight new boots each. The recorded intervals were 1.003–1.009 seconds for the probe and 2.003–2.011 seconds for scale, rounded to milliseconds. The verifier rejected 192 modified transcripts and rechecked the previous 72 boot records offline.
