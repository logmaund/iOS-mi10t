# Darwin userspace compatibility for iOS 27.0.1

The local CPU-only resolver found providers for all 705 imports declared by launchd in iPhone13,1 build 24A446. The Mac and a program running under the emulated XNU kernel agreed on every lookup as measured by an ordered checksum. The Razer now runs [Test 11](../../usb-log/test11.md). The guest still uses the project's own static init.

The test reads Apple binaries as data. It never maps them for execution, applies fixups, starts the Apple dynamic linker or launches services. A matching symbol name alone gives no assurance that its library can run on the target.

## Results on December 13, 2026

- The Python index matched all 4,684 names and unslid addresses reported by the local ipsw tool. The main cache and its 77 subcaches supplied 103 mapped regions. The independent indexer also used the symbols sidecar.
- Ten launchd library references led to 56 distinct libraries in the cache, including dependencies. One weak dependency, libobjc-env.dylib, was outside that index. It did not prevent any of the 705 import lookups.
- The resolver found 103 symbols in the named library and 602 via re-exports. It checks both explicit re-export entries and libraries re-exported as a whole. It does not include future dynamic loads.
- The C reader counted the fixup sites in each file. The results agreed with the Mac's dyld_info tool. A single imported symbol can have several sites.

| File | Rebases | Binds | Authenticated rebases | Authenticated binds | Total |
| --- | ---: | ---: | ---: | ---: | ---: |
| dyld | 1,178 | 0 | 657 | 0 | 1,835 |
| launchd | 1,058 | 115 | 389 | 909 | 2,471 |
| Combined | 2,236 | 115 | 1,046 | 909 | 4,306 |

Both files use 16 KiB pages and chained pointer format 12. The [current test linker](../../usb-log/multi/linker.c) rejects LC_DYLD_CHAINED_FIXUPS and supports only the project's small classic binding test. These files need real runtime mapping, authenticated pointer support, initialization and kernel service compatibility before execution. The [follow-up interpreter experiment](../chains/README.md) runs project-owned plain ARM64 fixtures with chained imports and re-exports in QEMU. The [ARM64e experiment](../dynprobe/README.md) runs a fixed format 12 test with project-built libraries in a separate VM.

## Paths from launchd to providers

The Mac matched every binding in file order against a fresh dyld_info report, including the library, symbol, weak flag and authentication flag. Separate Python and C readers traced all 705 import records through the shared cache to 31 providers. The C reader also ran under the storage test kernel using read-only APFS mounts. An import can appear at several binding sites.

| Path | Imports | Ordinary sites | Authenticated sites | Total sites |
| --- | ---: | ---: | ---: | ---: |
| Direct | 103 | 62 | 159 | 221 |
| Whole library re-export | 581 | 53 | 721 | 774 |
| Named symbol re-export | 4 | 0 | 4 | 4 |
| Whole library then named symbol | 17 | 0 | 25 | 25 |
| Total | 705 | 115 | 909 | 1,024 |

The second FNV-1a checksum was 8703350795840793667 on the Mac and in the guest. It covers each site's little-endian two-byte import index, one authentication byte, a zero-terminated path string and each destination library name terminated by zero. The path uses L for an entire library, S for a named symbol and the empty string for a direct lookup. The summary labels direct lookups D. This checks routing and import identities. It leaves address adjustment and execution untested.

The [three-library test](../dynprobe/README.md#three-library-test) exercises the two-step pattern with project-owned symbols.

## Shared cache mappings and startup metadata

The native Mac reader and the XNU guest each held 103 private read-only mappings open simultaneously across 78 cache files. They mapped 5,934,891,008 bytes of virtual address space, about 5.53 GiB. The operating system chose each address independently. The reader translated the preferred cache addresses to locations within those views. These are demand-paged file mappings. The test does not require 5.53 GiB of physical memory, reserve the original address range, apply slides or request executable pages.

The readers compared the first, middle and last 16 KiB pages of each region against ordinary file reads, skipping duplicate positions in short regions. The 283 sampled pages and the region address, size and offset fields gave FNV-1a 355335801797105856 in both builds and in the independent Python reader. The C resolver then read cached library headers, export tries and startup tables through the views. All 103 views were released. Sampling does not verify every byte.

The 56-library walk found the following 14 initializer offsets. Each resolved to a four-byte-aligned location within its own library's executable `__text` section. The test read the first four bytes at each location as data. The startup checksum of 7598684392163396425 covers library bases in discovery order, selected section names and ranges, raw tables and the target bytes. The checks follow Apple's [Mach-O section definitions](https://github.com/apple-oss-distributions/xnu/blob/main/EXTERNAL_HEADERS/mach-o/loader.h) and [initializer validation](https://github.com/apple-oss-distributions/dyld/blob/main/common/MachOAnalyzer.cpp).

| Library | Initializer offsets |
| --- | ---: |
| libSystem.B.dylib | 1 |
| libc++.1.dylib | 2 |
| libc++abi.dylib | 1 |
| libswiftCore.dylib | 6 |
| libswift_Concurrency.dylib | 3 |
| libsystem_trace.dylib | 1 |

Six libraries also supplied 70 non-lazy Objective-C class list entries in total. The reader counted eight-byte slots without dereferencing them. It found no non-lazy category entries. These counts do not establish how many methods will run.

The dry run starts from the ten direct dependencies in load command order. It defers 57 upward links, skips the absent weak reference and visits each reachable image once. A link from libsystem_trace to libsystem_asl returns to an active library. Both readers record this edge, avoid recursion through it and finish all 56 libraries. The resulting completion order gives FNV-1a 2217183419250303345 over zero-terminated library names. This is a model for testing cycle handling. Actual dyld initialization order, Objective-C registration and calls to initializers remain unverified.

## Reproduce on the Mac

Use the [single-stick environment](../storage/README.md) after creating the combined disk. Allow 12 GiB of free space for staging. The inspection directory uses about 6.6 GiB. Run here with macOS Command Line Tools including dyld_info, the lab Python environment, ipsw, 7zz and unzbm.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
"$py" -B prepare.py "$lab"
"$py" -B check.py "$lab"
"$py" -B controls.py "$lab"
```

[prepare.py](prepare.py) verifies local APFS files before first extraction, stages only the needed startup files and cache components in the private lab, and invokes a second index reader. A clean second extraction yielded a byte-identical audit report. [audit.py](audit.py) follows the Mach-O load commands and export tries, records each lookup and compares the cache index with the independent reader.

[check.py](check.py) compiles [resolver.c](resolver.c) twice. The Mac version reads staged files. The guest version reads through XNU system calls and the three read-only APFS mounts on a disposable clone of the virtual USB disk. Both feed each requested library, symbol, provider and weak/strong flag in order into FNV-1a. Each field ends with a zero byte. The expected 64-bit value is 3006449947074960934. This checksum detects discrepancies and is separate from the SHA-256 verification of input files.

The resolver is deliberately specific to this profile. The test requires the cache UUID, file counts, exact ordered result and fixup totals. The 55 negative controls cover metadata, site order, intermediate libraries, provider changes, incomplete logs, mapping ranges, initializer targets and graph traversal. Positive controls exercise small mappings, target boundaries and a synthetic dependency cycle.

The private output files relative to the lab are storage-lab/userspace/audit.json, storage-lab/userspace/host.log and storage-lab/stick-userspace.log. The four counts on each DSC sites line use the order of the four fixup columns above. The QEMU harness ends the guest after the final marker.

The file readers use Apple's definitions for the [cache format](https://github.com/apple-oss-distributions/dyld/blob/main/include/mach-o/dyld_cache_format.h), [fixup chains](https://github.com/apple-oss-distributions/dyld/blob/main/include/mach-o/fixup-chains.h) and [Mach-O commands](https://github.com/apple-oss-distributions/xnu/blob/main/EXTERNAL_HEADERS/mach-o/loader.h).
