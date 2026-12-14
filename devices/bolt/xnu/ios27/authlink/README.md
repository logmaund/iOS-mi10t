# ARM64e dynamic linking comparison

On December 13, 2026 the Apple Silicon Mac ran a project-built ARM64e executable with two local libraries. The native program matched the system loader across 205 signing configurations. Under the archived Test 10 kernel, both QEMU guests stopped at the prerequisite check before attempting to populate the callback table. The Razer and ESP32 were untouched.

## What the Mac verified

[profiles.py](profiles.py) checks the two local iOS 27.0.1 build 24A446 files against the saved inventory. It reads [format 12 chained pointers](https://github.com/apple-oss-distributions/dyld/blob/main/include/mach-o/fixup-chains.h) as data. For each authenticated location it compares the operation, key class, address diversity, discriminator, target symbol or rebase address and weak-import flag against a fresh dyld_info report. The reader is scoped to these images and our fixture. It expects single chains on 16 KiB pages and ordinary uncompressed import records. It does not verify the final library provider or load iOS code.

| Input | Authenticated locations | With address diversity |
| --- | ---: | ---: |
| dyld | 657 | 609 |
| launchd | 1,298 | 1,225 |
| Total | 1,955 | 1,834 |

The [Mac test](native.py) groups those locations by bind or rebase, instruction or data key, address diversity and numeric discriminator. It generates one [typed C field](matrix.c) per unique combination. All targets are our own functions or constants. Only the signing configuration is reused. See [Clang's pointer authentication description](https://clang.llvm.org/docs/PointerAuthentication.html) for how storage addresses affect the representation.

The test inspects the resulting executable to confirm all 205 configurations. It calls or reads every field initialized by macOS dyld, repeats the assignments with the compiler at those same storage addresses, compares the full table byte for byte and uses the fields again. No pointer values are logged. macOS dyld handles library loading and symbol resolution throughout.

A second [seven-field table](table.c) tests a live change of provider. It loads a separate build of [leaf.c](leaf.c), obtains its typed interface, switches the table, restores the original provider and closes the alternate library. The restored bytes and results must agree with the originals. With one unchanged macOS executable, the two runs returned 57 → 61 → 57 and 61 → 57 → 61. A missing alternate and a distinct file with equivalent behavior both failed as expected.

## Where the guest stopped

[guest.py](guest.py) builds a static ARM64e probe with the same address-diversity check as the native program. It stores a single function in three independent locations and repeats that test with a data pointer. On the Mac at least two representations differed for each type. On QEMU max and Cortex-A55 all three were identical for each type. The probe returned 74 by design and the kernel continued to its shell. Cortex-A55 logged instruction emulation. [controls.py](controls.py) rejected 15 altered logs.

This result gives no evidence of working address-dependent signing in the current guest. It cannot identify the cause or establish physical phone capabilities. The guest did not run the dynamic comparison. Its [experimental loader](../chains/README.md) still handles only the plain ARM64 format 2 fixture. The [follow-up kernel experiment](../pac-kernel/README.md) kept the archived kernel as the baseline and ran the seven-slot probe and 205 signing configurations under a separate ARM64e build in QEMU.

## Reproduce

Use the [Test 10 environment](../../usb-log/test10.md) and [local inspection files](../userspace/README.md) on an Apple Silicon Mac with the ARM64e toolchain. Run from this directory.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
"$py" -Bu native.py "$lab"
"$py" -Bu guest.py "$lab"
"$py" -B controls.py "$lab"
```

The private storage-lab/authlink directory contains native.log, guest.log, max.log, cortex-a55.log and the QEMU-only package. The Mac binaries and generated fields are temporary. The upstream guest root build emits the same Mac SDK warnings as the [static probe](../arm64e/README.md).
