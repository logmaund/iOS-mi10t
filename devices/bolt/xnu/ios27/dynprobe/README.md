# Authenticated ARM64e library calls under emulated XNU

On December 13, 2026, the [experimental ARM64e kernel](../pac-kernel/README.md) started a dynamically linked, project-built executable in QEMU. The guest interpreter opened a separate library from the RAM disk. Replacing the library changed the program's result while the executable and interpreter stayed byte-identical. All eight guests returned to the shell.

| RAM disk | QEMU max | QEMU Cortex-A710 | What happened |
| --- | ---: | ---: | --- |
| Original provider | 57 | 57 | All function and data checks passed |
| Reordered provider | 61 | 61 | The guest found the moved function and used the new implementation |
| Library absent | 111 | 111 | The interpreter stopped at file open |
| Unexpected provider of the same size | 114 | 114 | The interpreter rejected the file before binding |

## Scope of the experiment

[fixture.py](fixture.py) uses Clang and Apple's linker to generate the executable, the dylibs and an independent test interpreter. The project uses an empty link-time libSystem interface to satisfy the linker. The images declare that dependency and import zero symbols from it. The guest has no libSystem implementation. The executable and interpreter are freestanding and specific to this experiment.

The host checks the [format 12 records](https://github.com/apple-oss-distributions/dyld/blob/main/include/mach-o/fixup-chains.h) against dyld_info. It generates a fixed layout for these exact files. The [application](app.c) has seven reference fields plus one field per unique signing configuration from the [read-only inventory](../authlink/README.md) of iOS 27.0.1 launchd and dyld. Its 212 fields include 10 references to imported symbols and 202 references within the executable. All targets are project functions and constants. The iOS files supply only configuration numbers and categories. No Apple iOS software was run.

The [guest interpreter](loader.c) checks the fixture layout, resolves the two imported names in the provider's export trie and uses [typed Clang assignments](https://clang.llvm.org/docs/PointerAuthentication.html) to populate the table at its final address. It makes the table read-only before calling the application. The second library changes the bias from 2 to 4 and moves the function from offset 0x4000 to 0x401c. The program calls or reads every field before returning its result. The two providers ran on separate boots.

This interpreter requires a host-generated plan and recognizes only this application and two library builds. Its CRC check detects fixture mix-ups inside the private RAM disk. The host verifies the packaged files separately. This test leaves general dependency resolution, shared-cache loading and Apple service startup open. The phone hardware remains untested for this milestone.

## Three-library test

The [shared-cache inspection](../userspace/README.md#paths-from-launchd-to-providers) found 25 authenticated binding sites in launchd that use two forwarding steps. The optional relay test builds a second executable with the same 212 fields. Both imported symbols name libRelay. The guest follows a [whole-library re-export](https://github.com/apple-oss-distributions/xnu/blob/main/EXTERNAL_HEADERS/mach-o/loader.h) to libBridge and checks its individual symbol records for libProbe. The interpreter reads the intermediaries as metadata. Only libProbe supplies code and data to the program.

[relay.py](relay.py) builds the intermediary variants with the Apple linker. The [guest checks](relay.h) require the expected dependency names, command types, symbol spellings and library ordinals in the fixed test layout. Each case keeps a valid leaf library present, including every failure case. The interpreter and executable stay byte-identical within the suite. This is a fixture-specific loader with a host-generated plan. It does not load the Apple shared cache for execution.

| Intermediate libraries | Provider | QEMU max | Cortex-A710 |
| --- | --- | ---: | ---: |
| Both re-exports present | Original | 57 | 57 |
| Both re-exports present | Reordered | 61 | 61 |
| Ordinary dependency instead of a whole-library re-export | Original | 120 | 120 |
| Named data re-export missing | Original | 121 | 121 |
| libBridge absent | Original | 122 | 122 |

The three failure codes are expected early stops before binding. Every guest returned to its shell. The separate cache reader and this executable test use different XNU builds.

## Reproduce on the development Mac

Use the [ARM64e kernel build and matrix reference](../pac-kernel/README.md), the existing [iOS inspection inputs](../userspace/README.md), and the local Apple and LLVM toolchains. From this directory run the two commands below. The test starts the pair of QEMU models concurrently per case. The existing guest root builder emits Mac SDK warnings while cross-compiling.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
"$py" -Bu test.py "$lab"
"$py" -B controls.py "$lab"
"$py" -Bu test.py --relay "$lab"
"$py" -B controls.py --relay "$lab"
```

The private output directory is storage-lab/pac-kernel/dynprobe/full. It contains summary.log, eight serial logs, the generated layout and the fixture images. [controls.py](controls.py) checks the files in each of the four packaged disks, verifies each original report and rejects 84 altered reports. Rebuilding the prior static test with the shared RAM disk helper reproduced its original SHA-256.

The relay suite saves its separate summary and ten serial logs in storage-lab/pac-kernel/relay/full. The five packaged images passed verification and 122 altered reports were rejected.
