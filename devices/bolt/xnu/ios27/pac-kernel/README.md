# XNU user pointer signing in QEMU

New shared XNU runs use [both QEMU profiles](../../../../paired-qemu.md). The earlier single-machine measurements below describe the original experiments. The paired checks require fresh profile-specific logs.

On December 13, 2026, a separate ARM64e build of XNU 12377.121.6 ran the same seven-slot test that stopped under the archived Test 10 kernel. Both the max and Cortex-A710 virtual CPUs produced the same change in behavior. A second RAM disk then exercised all 205 signing configurations from the [Mac comparison](../authlink/README.md) with two static project programs.

| Kernel and program | QEMU max | QEMU Cortex-A710 |
| --- | --- | --- |
| Test 10 ARM64, original probe | Identical function and data representations, stopped at 74 | Same, stopped at 74 |
| ARM64e, original probe | Both varied by storage address, seven slots passed, exit 57 | Same, exit 57 |
| ARM64e, two static programs | 205 configurations passed in each, exits 57 and 61 | Same, exits 57 and 61 |

Each guest returned to its shell. The ARM64e loader reported a successful round trip, no key mismatches and 32,960 signed kernel pointers with zero skipped. No run logged a kernel panic or HakiOS instruction emulation. All six original reports passed validation and 66 altered reports were rejected.

## What changed

[build.py](build.py) verifies that the original build product in usb-log06 matches the Test 10 archive. It copies the assembled kernel source without its build directory, and uses separate dependencies and output. The build selects HakiOS's ARM64e configuration with an ARMv8.3-A compiler target. The existing ARM64 baseline targets ARMv8.2-A. The comparison isolates the kernel build as a whole. It does not isolate an individual compiler option.

[experiment.py](experiment.py) uses the same loader source, boot arguments, 3 GiB of guest RAM and [QEMU CPU models](https://www.qemu.org/docs/master/system/arm/cpu-features.html) for both kernels. A private copy of the loader prints only the results of its key and signing checks. The RAM disk and original test executable were byte-identical across the four comparison boots. The new kernel runs only in QEMU.

[matrix.py](matrix.py) reuses the numeric signing configurations from the read-only iOS 27.0.1 inventory. For each configuration, Clang generates a typed field referencing a local test function or constant. The program assigns each field, uses it, repeats the assignment at the same address and compares the representations. The two executables have different compiled constants. Both are statically linked. The guest never maps iOS code or starts Apple's dyld. These results show address-dependent signing and successful use of valid pointers. They do not measure the physical Razer or Mi 10T, establish full authentication enforcement, or demonstrate guest dynamic loading.

The [guest dynamic linking experiment](../dynprobe/README.md) subsequently ran a project-owned ARM64e executable and separate test library using this kernel.

## Local reproduction

Use the [Test 10 workspace](../../usb-log/test10.md) with the original usb-log06 build tree, the [authlink guest root](../authlink/README.md) and the verified [inspection inputs](../userspace/README.md). The private test directory is storage-lab/pac-kernel. The Mac command line tools emit SDK warnings during the existing freestanding RAM root build. From this directory run the following commands.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
"$py" -Bu build.py "$lab"
"$py" -Bu experiment.py "$lab"
"$py" -Bu matrix.py "$lab"
"$py" -B controls.py "$lab"
```

The summaries are summary.log and matrix.log. The 12 paired guest logs are named by mode, phone profile and CPU. The comparison root SHA-256 was `50a8f500b45cd2bf00cd3e28c7b5734503bdf3d54b373abd6a4bd14a9db3d59f`. The kernel embeds the build time, so its hash can change across rebuilds.
