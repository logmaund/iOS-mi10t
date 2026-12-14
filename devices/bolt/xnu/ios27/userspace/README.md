# Darwin userspace compatibility for iOS 27.0.1

The local CPU-only resolver found providers for all 705 imports declared by launchd in iPhone13,1 build 24A446. The Mac and a program running under the emulated XNU kernel agreed on every lookup as measured by an ordered checksum. The Razer remains on Test 10. The guest still uses the project's own static init.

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

Both files use 16 KiB pages and chained pointer format 12. The [current test linker](../../usb-log/multi/linker.c) rejects LC_DYLD_CHAINED_FIXUPS and supports only the project's small classic binding test. These files need real runtime mapping, authenticated pointer support, initialization and kernel service compatibility before execution. The [follow-up interpreter experiment](../chains/README.md) runs project-owned plain ARM64 fixtures with chained imports and re-exports in QEMU. The format 12 ARM64e work remains open.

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

The resolver is deliberately specific to this profile. The test requires the cache UUID, file counts, exact ordered result and fixup totals. The 13 controls exercise metadata parsing and detection of missing or changed results.

The private output files relative to the lab are storage-lab/userspace/audit.json, storage-lab/userspace/host.log and storage-lab/stick-userspace.log. The four counts on each DSC sites line use the order of the four fixup columns above. The QEMU harness ends the guest after the final marker.

The file readers use Apple's definitions for the [cache format](https://github.com/apple-oss-distributions/dyld/blob/main/include/mach-o/dyld_cache_format.h), [fixup chains](https://github.com/apple-oss-distributions/dyld/blob/main/include/mach-o/fixup-chains.h) and [Mach-O commands](https://github.com/apple-oss-distributions/xnu/blob/main/EXTERNAL_HEADERS/mach-o/loader.h).
