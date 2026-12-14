# iOS 27.0.1 startup comparison

This comparison preserves the original service managers as a baseline. The [new configuration reader](../config/README.md) parses the full catalog and standalone files in a separate paired test.

On December 14, 2026, Apollo and Bolt reproduced the same two gaps. The project interpreter has no usable iOS shared cache in its boot environment. The project service managers accept none of the job definitions tested from build 24A446. Each comparison boot ran our own PID 1 and returned to the Darwin shell. Apple programs stayed on the Mac.

## Paired measurements

The [guest probe](probe.c) ran on both [QEMU virt profiles](../../../../paired-qemu.md). For each profile we used the Test 11 kernel with its ARM64 CPU proxy and QEMU max, then the experimental kernel with Cortex-A710 and max. Each pair shared its kernel and RAM disk. Each value below held across all four boots per profile.

| Check | Apollo · Mi 10T | Bolt · Razer Phone 2 |
| --- | ---: | ---: |
| Comparison boots reaching the shell | 4/4 | 4/4 |
| Project Objective-C client exit status | 57 | 57 |
| Project job controls accepted | 5/5 | 5/5 |
| Apple library install names found as standalone files | 0/56 | 0/56 |
| Main ARM64e shared cache at its expected path | Absent | Absent |
| Original system launch catalog at its expected path | Absent | Absent |
| Standalone jobs accepted in original encoding | 0/659 | 0/659 |
| Re-encoded catalog entries with a readable binary Label | 636/729 | 636/729 |
| Re-encoded catalog entries accepted as complete jobs | 0/729 | 0/729 |

The three positive file checks read Mach-O headers from the RAM root. They found an ARM64 executable at `/sbin/launchd`, an ARM64 interpreter at `/usr/lib/dyld` and our ARM64 class library. The probe requires ENOENT for each absent path. A cache can supply an install name without a standalone file. The [separate storage experiment](../README.md) read mounted volumes as data. This comparison uses the small boot root with a private configuration sample at `/usr/lib/catalog.dat`.

## From the first process to its libraries

The Mac [inventory](../userspace/README.md) checks the local iPhone13,1 files against their recorded hashes. Both Apple startup programs are ARM64e and use format 12 chained pointers on 16 KiB pages. Together they have 4,306 fixup sites, including 1,955 authenticated sites. The [ARM64e fixture](../dynprobe/README.md) tested a fixed layout with project targets. The [interpreter in these boots](../arm64-objc/README.md) supports the project's ARM64 clients. Neither experiment has run the Apple loader.

Apple launchd declares seven regular and three weak library loads. Its 705 distinct imports include 704 ordinary imports and one weak import. The Apple cache resolves all 705 to 31 providers, including 602 through re-exports. The 56-image dependency walk also finds 14 initializer offsets and 70 non-lazy Objective-C class entries. The walk cannot tell us which execution paths are essential for a particular boot.

| Largest final providers | Import names | Evidence in this project |
| --- | ---: | --- |
| libsystem_kernel | 193 | Selected direct system calls and [source-built Mach initialization](../layout/libkernel/README.md) work in project clients |
| libxpc | 134 | Private message format and service registry |
| libsystem_c | 85 | Small freestanding clients and C fixtures |
| libswiftCore | 65 | No Swift runtime in this guest root |
| libdispatch | 63 | Project event and worker tests |

The linked `libClasses.dylib` exports 23 names also imported by launchd. All 23 belong to the libobjc dependency. The library has a different install name and implements a limited class model. An export name cannot establish matching calling conventions, class behavior or service semantics. The other 682 names are absent from this particular library. The cache already has providers, so this count is a guide to what to exercise when integrating the loader.

## What the service manager can read

The [input builder](catalog.py) pins the hashes of the system catalog and all 660 main-directory plists. It excludes one unlabeled jetsam properties file. The remaining 659 original jobs include 465 binary and 194 XML files. The catalog's LaunchDaemons dictionary contains all 659 paths plus 70 entries from other directories. Three overlapping definitions have different fields. The two populations overlap and the catalog includes conditional jobs. Its size gives no count of processes that must run at startup.

The second pass uses Python plistlib to serialize each of the 729 catalog dictionaries to its own bplist00 record, preserving key order. These measurements depend on that encoding. The guest never attempts to interpret the full catalog as one job. The host supplies the expected label and executable path for each binary record. This gives the existing policy parser the right identity even for unfamiliar jobs. The XML parser retains its project program restrictions. No definition is dispatched.

| First reader limit or progress | Original jobs | Re-encoded entries |
| --- | ---: | ---: |
| Above 2 KiB | 82 | 46 |
| Within 2 KiB but above 64 binary objects | 59 | 45 |
| Binary root dictionary too large for field lookup | 2 | 2 |
| Binary Label matched | 368 | 636 |
| XML within size limit | 148 | 0 |

The guest measures size, binary table opening, exact label matches and complete job acceptance. The Mac independently classifies the limits by path. All 729 indexed jobs omit at least one key the original [binary parser](../bplist/binary.h) requires. Of these jobs, 391 declare multiple Mach services, 419 include LaunchEvents and 55 explicitly set RunAtLoad to true. KeepAlive appears as a boolean in 62 jobs and as a dictionary in 66.

| Catalog example | Re-encoded bytes | Mach services | Missing fields required by our binary parser |
| --- | ---: | ---: | --- |
| runningboardd | 373 | 3 | Disabled |
| backboardd | 1,348 | 21 | Disabled, ThrottleInterval |
| SpringBoard | 2,998 | 39 | Disabled |

All three examples use boolean KeepAlive. Our binary reader expects a dictionary, one Mach service named after the job and exactly seven top-level entries. Increasing the buffer alone would still leave all three outside the schema.

## Next engineering checks

1. The [project policy test](../config/README.md) now checks startup decisions and private Mach registration. Device-specific load conditions and event delivery remain open.
2. The [paired cache test](../cache/README.md) now maps the original cache read-only in a separate guest process. The [runtime layout test](../layout/README.md) combines relative placement with project ARM64e binding and initialization.
3. Validate actual service contracts, starting with event delivery, process creation, bootstrap IPC and dispatch. The current IPC tests cover our protocol. Apple service behavior, graphics, input and physical Qualcomm hardware remain unverified.

## Reproduction

From the fork root with the existing private lab, pinned extracted images, userspace inventory, 7zz and QEMU available, run the comparison alone with

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/compat
"$lab/.venv/bin/python" -Bu "$suite/test_compat.py" "$lab"
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab"
```

Use `tools/test-phones.py --startup` for the full suite with the same interpreter. Add `--verify-only` to recheck the saved artifacts. The verifier checks both profile images, the embedded kernels and RAM roots, configuration bytes, import names and precise guest output. It rejected 96 altered transcripts. Local results are in `storage-lab/pac-kernel/compat` under the lab. The file `comparison.json` lists imports, per-path reader limits, selected job properties and the verified outcomes. Keep that file and the generated images local.
