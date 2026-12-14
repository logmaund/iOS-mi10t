# Apple libkernel startup in paired XNU guests

The `--libkernel` workload runs Apple's open-source libkernel startup routines inside both project interpreters. [The build](../apple_build.py) compiles the lab's XNU 12377 copies of `mach_init.c`, `_libkernel_init.c` and `init_cpu_capabilities.c` unchanged into a static archive. It checks the SHA-256 of those files and the initialization interface header, then checks the symbols in each linked interpreter.

## Paired results

On December 14, 2026 all eight QEMU boots passed. Each boot recorded three launches, three post-fork checks and three successful client exits with status 57. The cache metadata agreed with the independent Mac reader in all 24 launches.

| Profile | ARM64 | ARM64e | Client launches |
| --- | --- | --- | --- |
| Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 12/12 |
| Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 12/12 |

Both guests use the [QEMU virt profiles](../../../../../paired-qemu.md). Their experimental ARM64e CPU features do not establish support on either physical device.

## What executes

The [guest bridge](bridge.c) calls `__libkernel_init` before any project library constructor or Objective-C load method runs. The following checks happen in each fresh process.

1. Task, reply, page size and callback state must start empty. Apple's initializer installs the minimal callback table and calls `mach_init`. Its commpage reads must give user and kernel shifts of 14, sizes of 16,384 and masks of 16,383. Apple's `host_page_size` must agree.
2. The bridge uses the initialized task and reply ports for two `mach_port_type` requests. XNU must confirm a send right for the task and a receive right for the reply port. A second `mach_init` must preserve the reply port and leave both trap counts at one.
3. The bridge calls `__libkernel_init_late` with optional features disabled. A child runs `_mach_fork_child`, repeats the live port checks and tests idempotence. Trap counters must increase only in the child. The parent waits for a clean exit and checks its own ports again.
4. The interpreter continues into the project libraries and client. After the client returns, the original ports must still work. The [supervisor](../supervisor.c) checks overlapping process lifetimes, both exits and a third launch.

## What comes from iOS 27

The [guest metadata reader](cache_check.h) and the independent Mac reader start at `/usr/lib/libSystem.B.dylib` on the read-only 24A446 system cryptex. Both trace the five named routines above through a library reexport to `/usr/lib/system/libsystem_kernel.dylib`. Their 42-image dependency walk covers five initializer offsets across four images and 64 non-lazy class slots. Its metadata digest is 5936476915550920187. The five export names and five initializer offsets describe different things. The test never invokes a cache address.

## Scope

The [SDK declarations](abi.h) fill gaps in the lab headers. The bridge supplies Mach trap wrappers, two storage slots and an instrumented empty pthread hook. The original callback table has no allocator or lookup service. The separate [allocation and thread workload](callbacks.md) adds version 5 callbacks and two XNU workers. Environment and Apple vectors are empty. The compiler warns about an upstream integer-to-pointer assignment in the PFZ parser, which these inputs leave unused. This covers early Mach initialization only. The prebuilt iOS libSystem initializer, full threading and allocation services, Objective-C registration of Apple classes and SpringBoard remain untested.

## Reproduce

From the repository root, use the local XNU sources, the existing lab SDK and toolchain, and the same private inputs as the [layout tests](../README.md).

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --libkernel
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --libkernel
```

The paired `--startup` runner includes this workload. The lab stores the inventory, source hashes, binaries, boot summaries and serial logs locally in `storage-lab/pac-kernel/apple-init`.
