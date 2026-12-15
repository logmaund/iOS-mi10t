# Mi 10T and Razer Phone 2 in QEMU

Both profiles boot the same XNU kernel and RAM disk for each case. A small, separately compiled UEFI loader gives XNU a different memory limit and a headless framebuffer for each phone. The guest still identifies its board as QEMU virt.

| Setting | Apollo · Mi 10T | Bolt · Razer Phone 2 |
| --- | ---: | ---: |
| VM memory | 6 GiB | 3 GiB |
| Loader cap | 4 GiB | 1.5 GiB |
| XNU memory observed | 4,095 MiB | 1,407 MiB |
| Panel in guest RAM | 1080 × 2400 | 1440 × 2560 |
| Row bytes | 4,352 | 5,760 |
| ARM64 CPU proxy | Cortex-A76 | Cortex-A55 |
| Shared comparison CPU | QEMU max | QEMU max |

The [Apollo profile](apollo/profile.toml) uses the collaborator’s 6 GiB configuration and 4 GiB request. Its 1,088-pixel stride adds eight pixels of synthetic padding per row. The [Bolt profile](bolt/profile.toml) uses the measured panel and the existing VM memory budget. The loader takes the largest available aligned range up to the cap. The observed Bolt range was 1,408 MiB. Each loader reserves the last MiB for logs.

The guest writes a full-size buffer in allocated memory. The firmware’s original 800 × 600 console and the kernel’s 1125 × 2436 logical display are separate from this buffer. The tests check the panel size and stride reported by XNU. They do not test physical display output. Both profiles use one virtual CPU, QEMU timers, GIC and virtual device tree. The host checks each phone’s device tree separately.

## Results through December 14, 2026

| Workload | Apollo | Bolt |
| --- | --- | --- |
| [Objective-C ownership](bolt/xnu/ios27/arm64-objc/README.md) across six cases and two CPU configurations | 12/12 | 12/12 |
| [Service supervision](bolt/xnu/ios27/services/README.md) with the archived and experimental kernels | 4/4 | 4/4 |
| [Mach IPC and service registration](bolt/xnu/ios27/mach/README.md) with two providers and a replacement worker | 4/4 | 4/4 |
| [XPC-style messages](bolt/xnu/ios27/xpc/README.md), discovery and on-demand startup | 4/4 | 4/4 |
| [Asynchronous IPC](bolt/xnu/ios27/async-ipc/README.md), two clients, dependencies and restart limits | 4/4 | 4/4 |
| [Persistent XML plists](bolt/xnu/ios27/plist/README.md) and launch policies on two APFS disks | 8/8 | 8/8 |
| [Binary launch policies](bolt/xnu/ios27/bplist/README.md), restart throttling and saved overrides | 8/8 | 8/8 |
| [Optional iOS 27 startup comparison](bolt/xnu/ios27/compat/README.md) against build 24A446 | 4/4 | 4/4 |
| [iOS service configurations, startup policies and Mach registration](bolt/xnu/ios27/config/README.md) with `--startup` | 4/4 | 4/4 |
| [iOS shared cache and SpringBoard dependency walk](bolt/xnu/ios27/cache/README.md) with `--startup` | 4/4 | 4/4 |
| [Cache layout inside the ARM64 and ARM64e project linkers](bolt/xnu/ios27/layout/README.md) with `--startup` | 4/4 | 4/4 |
| [Independent client launches with shared cache files](bolt/xnu/ios27/layout/README.md#independent-launches) with `--startup` | 4/4 | 4/4 |
| [Apple libkernel initialization from XNU source](bolt/xnu/ios27/layout/libkernel/README.md) with `--startup` | 4/4 | 4/4 |
| [Apple allocation wrappers and thread callbacks](bolt/xnu/ios27/layout/libkernel/callbacks.md) with `--startup` | 4/4 | 4/4 |
| [Apple early malloc and pthread thread-specific data](bolt/xnu/ios27/layout/libkernel/libs/README.md) with `--startup` | 4/4 | 4/4 |
| [Apple pthread creation, cleanup and join](bolt/xnu/ios27/layout/libkernel/libs/threads.md) with `--startup` | 4/4 | 4/4 |
| [Malloc-zone dispatch, mutexes and condition variables](bolt/xnu/ios27/layout/libkernel/libs/sync.md) with `--startup` | 4/4 | 4/4 |
| [libdispatch submissions, groups and semaphore waits](bolt/xnu/ios27/layout/libkernel/libs/dispatch.md) with `--startup` | 4/4 | 4/4 |
| [Blocks, asynchronous Objective-C callbacks and dispatch_once](bolt/xnu/ios27/layout/libkernel/libs/blocks.md) with `--startup` | 4/4 | 4/4 |
| [ARC captures, method lookup and main-thread delivery](bolt/xnu/ios27/layout/libkernel/libs/mainqueue.md) with `--startup` | 4/4 | 4/4 |
| [Main-thread timers, Mach port delivery and worker signals](bolt/xnu/ios27/layout/libkernel/libs/runloop.md) with `--startup` | 4/4 | 4/4 |
| [Asynchronous scale service, late reply and process replacement](bolt/xnu/ios27/layout/libkernel/libs/rpc.md) with `--startup` | 4/4 | 4/4 |
| [libxpc and Core Foundation imports, reexports and interpreter symbols](bolt/xnu/ios27/layout/frameworks.md) with `--startup` | 4/4 | 4/4 |
| [Mach channel synchronous and deferred sends, handoff and cancellation](bolt/xnu/ios27/layout/libkernel/libs/mach_channel.md) with `--startup` | 4/4 | 4/4 |
| [Concurrent replies, serial dispatch queues, Mach and timer sources](bolt/xnu/ios27/layout/libkernel/libs/queue_sources.md) with `--startup` | 4/4 | 4/4 |
| [Queue targeting, priorities, synchronous calls and timer deadlines](bolt/xnu/ios27/layout/libkernel/libs/scheduling.md) with `--startup` | 4/4 | 4/4 |
| [Dispatch data, Mach memory entries and asynchronous reads](bolt/xnu/ios27/layout/libkernel/libs/dispatch_data.md) with `--startup` | 4/4 | 4/4 |
| [XPC data dictionaries and cross-process memory entries](bolt/xnu/ios27/layout/libkernel/libs/xpc_data.md) with `--startup` | 4/4 | 4/4 |
| [Typed XPC values, nested dictionaries and service connections](bolt/xnu/ios27/layout/libkernel/libs/xpc_values.md) with `--startup` | 4/4 | 4/4 |
| [Anonymous endpoints, UUIDs, dates and named service recovery](bolt/xnu/ios27/layout/libkernel/libs/xpc_endpoints.md) with `--startup` | 4/4 | 4/4 |
| [XPC object copies, types and one-shot replies](bolt/xnu/ios27/layout/libkernel/libs/xpc_objects.md) with `--startup` | 4/4 | 4/4 |
| [XPC connection errors, fileports and deferred replies](bolt/xnu/ios27/layout/libkernel/libs/xpc_transfer.md) with `--startup` | 4/4 | 4/4 |
| [Bootstrap registration, queued requests and worker lifetime](bolt/xnu/ios27/layout/libkernel/libs/bootstrap.md) with `--startup` | 4/4 | 4/4 |
| [Shared memory and string routines, bounded reads and thread-local errors](bolt/xnu/ios27/layout/libkernel/libs/byte_strings.md) with `--startup` | 4/4 | 4/4 |
| [Unfair locks, typed allocation and guest file operations](bolt/xnu/ios27/layout/libkernel/libs/system.md) with `--startup` | 4/4 | 4/4 |
| [Objective-C lookup, allocation, dispatch and nested pools](bolt/xnu/ios27/layout/libkernel/libs/objc_runtime.md) with `--startup` | 4/4 | 4/4 |
| [Tagged receivers and the read-only iOS class index](bolt/xnu/ios27/layout/libkernel/libs/tagged.md) with `--startup` | 4/4 | 4/4 |
| [Superclass resolution and Objective-C method tables](bolt/xnu/ios27/layout/methods.md) with `--startup` | 4/4 | 4/4 |
| [Inherited Objective-C lookup and category dispatch](bolt/xnu/ios27/layout/lookup.md) with `--startup` | 4/4 | 4/4 |
| [Objective-C proxy allocation, initialization and ownership](bolt/xnu/ios27/layout/instances.md) with `--startup` | 4/4 | 4/4 |
| [Instance variables and designated initializers](bolt/xnu/ios27/layout/ivars.md) with `--startup` | 4/4 | 4/4 |
| [SpringBoard scalar property accessors](bolt/xnu/ios27/layout/properties.md) with `--startup` | 4/4 | 4/4 |
| [Relocated SpringBoard startup through the first pool](bolt/xnu/ios27/layout/springboard.md) with `--startup` | 4/4 | 4/4 |
| [SpringBoard defaults and conditional transaction request](bolt/xnu/ios27/layout/springboard.md) with `--startup` | 4/4 | 4/4 |
| [BaseBoard UI priority and XNU policy readback](bolt/xnu/ios27/layout/springboard.md) with `--startup` | 4/4 | 4/4 |
| [SpringBoard startup signpost and user mode](bolt/xnu/ios27/layout/springboard.md) with `--startup` | 4/4 | 4/4 |
| [SpringBoard launch queue and process I/O policy](bolt/xnu/ios27/layout/springboard.md) with `--startup` | 4/4 | 4/4 |
| [SpringBoard SQLite configuration and AppSupport defaults](bolt/xnu/ios27/layout/springboard.md) with `--startup` | 4/4 | 4/4 |
| [SpringBoard language notifications and NSLocale](bolt/xnu/ios27/layout/springboard.md) with `--startup` | 4/4 | 4/4 |
| [Worker reuse](bolt/xnu/ios27/workers/README.md) with 128 jobs and an intentionally short count | Passed | Passed |
| [ARM64e cleanup race](bolt/xnu/ios27/dynprobe/README.md) on Cortex-A710 | Passed | Passed |
| [ARM64e pointer checks](bolt/xnu/ios27/pac-kernel/README.md) on max, 205 profiles twice | Passed | Passed |

The six Objective-C cases returned 57, 59, 57, 150, 133 and 111 in both profiles. The last two deliberately fail startup or omit the library. Each boot must return to the Darwin shell. The default run covers 88 boots, 44 per profile. The two policy suites each use separate read-only APFS volumes with the same guest programs. The binary suite carries a guest-written override between boots through the Mac. The worker reuse, cleanup race and pointer checks used existing project test packages and remain separate.

**What would help from a physical Mi 10T** is a read-only report of the panel stride, framebuffer format, and largest aligned memory range available to the loader. Compare these against the table before interpreting Apollo results as hardware predictions. The tests use project userland. Snapdragon controllers, Adreno graphics, touch, UFS, and Apple userland execution remain unverified here.

## Run on the development Mac

From the fork root, with the existing HakiOS, LLVM, QEMU, local metadata and archived kernels available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
"$lab/.venv/bin/python" -B tools/test-phones.py
```

Use `--verify-only` to repeat the offline checks and revalidate saved images and logs. The default command verifies a temporary extraction of the pinned source archive, checks both board descriptions, runs the seven paired suites and verifies the results in `paired`, `services`, `mach`, `xpc`, `async-ipc`, `plist` and `bplist` under the lab’s `storage-lab/pac-kernel` directory. It uses local virtual disks only. No physical phone or external drive is needed.

Use `--startup` for 632 additional boots with the [private 24A446 inputs](bolt/xnu/ios27/compat/README.md). Eight measure the original fixture parsers, eight test the [service configuration reader](bolt/xnu/ios27/config/README.md) against the original files, eight mount the [shared cache](bolt/xnu/ios27/cache/README.md) read-only, and eight check the [runtime layout](bolt/xnu/ios27/layout/README.md) in the project interpreters. Eight more check concurrent clients and a fresh launch after both have exited. Eight run Apple’s source-built libkernel initialization in those clients. Eight add allocation and thread callbacks. Eight run the Apple early allocator and pthread key implementation. Eight add pthread creation, exit and join. Eight check malloc zones, mutex contention, timeouts, signal and broadcast. Eight exercise function-based dispatch, groups, barriers and semaphore waits. Eight check deferred Objective-C block captures and contended one-time initialization. Eight exercise ARC captures and a main queue that wakes twice. Eight check timers, Mach readiness and worker signals on the same kernel queue. Eight connect the loop to a separate service and check deadline handling and recovery. Eight compare the libxpc and Core Foundation imports with the project interpreters. Eight exercise the project Mach channels with a separate service process and a local peer. Eight check overlapping replies and the order of source cancellation on two serial queues. Eight check priority and ordering across a target chain, synchronous calls and timer resets. Eight check dispatch buffer lifetimes, read-only memory entries and asynchronous file delivery. Eight exchange inline and mapped data with a separate XNU service, including four rejected requests per client. Eight send nested values to the scale service and check reply snapshots and cancellation. Eight exercise listener callbacks and named service recovery after a provider exits mid-call. Eight check XPC deep copies, types and the routing of out-of-order replies. Eight check XPC errors, file descriptor transfers and deferred replies. Eight test bootstrap check-in, service lookup and shutdown with outstanding transactions. Eight check memory and string operations, page boundaries and per-thread errors. Eight check lock contention, allocation failures and file descriptors. Eight run the Objective-C client in the interpreter and check its arithmetic against a native Mac control. Eight test tagged objects and index classes from four cache images. Eight resolve external parents and read class and instance method tables. Eight check inherited lookup, category precedence and proxy sends. Eight create, initialize and release proxy objects using cache layouts. Eight check ivar offsets, designated initializers and strong fields. Eight call linked copies of checked SpringBoard scalar accessors. Eight run a relocated startup sequence through its first autorelease pool. Eight exercise the [SpringBoard defaults chain](bolt/xnu/ios27/layout/springboard.md) and its conditional transaction request. Eight verify BaseBoard UI priority changes through the guest XNU scheduler. Eight exercise the SpringBoard startup signpost and the single-user and multi-user branches. Eight check the launch queue and process I/O policy. Eight check SQLite configuration and AppSupport defaults. Eight check language notifications and NSLocale. Eight exercise [boot defaults, the system plist and build versions](bolt/xnu/ios27/layout/springboard.md#boot-defaults-and-system-version) using `7zz` and the private APFS system image. Eight check [Foundation paths and restore identifiers](bolt/xnu/ios27/layout/springboard.md#foundation-paths-and-the-restore-identifier) using read-only file access on the guest RAM disk. Eight exercise [NSFileManager and restore cache cleanup](bolt/xnu/ios27/layout/springboard.md#file-manager-and-restore-cache-cleanup) with temporary guest ramfs mounts. Eight check [container migration and persistent image cleanup](bolt/xnu/ios27/layout/springboard.md#container-migration-and-persistent-image-cleanup). Eight check [login sessions and wallpaper migration](bolt/xnu/ios27/layout/springboard.md#login-sessions-and-wallpaper-migration). Eight check [snapshot cleanup and restore writes](bolt/xnu/ios27/layout/springboard.md#snapshot-cleanup-and-restore-writes). Eight check [Chrono process notifications, session cleanup and Backlight host initialization](bolt/xnu/ios27/layout/springboard.md#chrono-session-cache-and-backlight). Eight check [FrontBoard configuration and UIKit principal class lookup](bolt/xnu/ios27/layout/springboard.md#uikit-principal-class-lookup). Eight check the [SpringBoard singleton and event loop](bolt/xnu/ios27/layout/springboard.md#springboard-singleton-and-event-loop). Eight check [FrontBoard workspace setup and window rendering](bolt/xnu/ios27/layout/springboard.md#frontboard-workspace-and-window-rendering). Eight check [scene orientation, keyboard startup and layer composition](bolt/xnu/ios27/layout/springboard.md#scene-orientation-keyboard-startup-and-layer-composition). Eight check [status services and the application controller](bolt/xnu/ios27/layout/springboard.md#status-services-and-the-application-controller). Eight check [display selection, SplashBoard, library observers and scene hosting](bolt/xnu/ios27/layout/springboard.md#main-display-splashboard-and-scene-hosting). Eight check [button routing, icon visibility and common startup](bolt/xnu/ios27/layout/springboard.md#hardware-buttons-icon-visibility-and-common-startup). Eight check [restart state, deferred migration and scene lookup](bolt/xnu/ios27/layout/springboard.md#restart-workspace-deferred-snapshots-and-scene-manager). Eight check [appearance updates, screenshot service initialization and user sessions](bolt/xnu/ios27/layout/springboard.md#appearance-events-screenshot-services-and-user-sessions). Eight check [local and external defaults, thermal and backlight setup](bolt/xnu/ios27/layout/springboard.md#local-and-external-defaults-thermal-and-backlight-setup). Eight check [authentication policy and observer setup](bolt/xnu/ios27/layout/springboard.md#authentication-policy-and-observer-setup). Eight check [modal alerts and startup deferral](bolt/xnu/ios27/layout/springboard.md#modal-alerts-and-startup-deferral). Eight check the [user notification center and post-launch services](bolt/xnu/ios27/layout/springboard.md#user-notification-center-and-post-launch-services). Eight check [scene coordinate space](bolt/xnu/ios27/layout/springboard.md#scene-coordinate-space). Eight check the [scene context binder handoff](bolt/xnu/ios27/layout/springboard.md#scene-context-binder-handoff). Eight check [foreground and background visibility](bolt/xnu/ios27/layout/springboard.md#foreground-and-background-visibility). Eight check [queued scene lifecycle notifications](bolt/xnu/ios27/layout/springboard.md#queued-scene-lifecycle-notifications). Eight check [isolated SpringBoard root layout](bolt/xnu/ios27/layout/springboard.md#isolated-springboard-root-layout). Eight check the [UIKit class initialization boundary](bolt/xnu/ios27/layout/springboard.md#uikit-class-initialization-boundary). Eight check [custom teardown registration](bolt/xnu/ios27/layout/springboard.md#custom-teardown-registration). Eight check the [controller weak hash table](bolt/xnu/ios27/layout/springboard.md#controller-weak-hash-table). Eight check [inherited trait lookup](bolt/xnu/ios27/layout/springboard.md#inherited-trait-lookup). Eight check [automatic class initialization](bolt/xnu/ios27/layout/springboard.md#automatic-class-initialization). Eight check [controller lifetime](bolt/xnu/ios27/layout/springboard.md#controller-lifetime). Eight check [the controller allocation stop](bolt/xnu/ios27/layout/springboard.md#controller-construction). Eight check [scene assistant lookup](bolt/xnu/ios27/layout/springboard.md#scene-assistant-lookup). Eight check [the delegate application context](bolt/xnu/ios27/layout/springboard.md#delegate-application-context). Eight check [extended sRGB](bolt/xnu/ios27/layout/springboard.md#extended-srgb). Eight check [UIKit color storage](bolt/xnu/ios27/layout/springboard.md#uikit-color-storage). The last eight check [AnimationKit registration metadata](bolt/xnu/ios27/layout/springboard.md#animationkit-registration). This brings the total to 720 boots, 360 per profile. Combine it with `--verify-only` to recheck all the saved results.

## Adding a shared test

Use [run_profiles](bolt/xnu/ios27/pac-kernel/phone_pair.py) with the standalone QEMU package, a workload label and the guest result checker. It compiles only the virtual loader and verifies the embedded payload. Each case runs on both profiles for every selected CPU mode. Use `profile-core` for the two CPU proxies or a literal CPU like `max` or `cortex-a710` on both. Save the returned rows and use `reports` to verify the two EFI hashes, payload identity, guest geometry, RAM and expected outcomes.

The paired path covers the current ARM64 Objective-C, dynamic ARM64e, worker and kernel comparison suites. Earlier standalone storage, boot-media and device diagnostics have their own harnesses. Their existing results are separate from these paired results. Historical reports without profile identifiers cannot satisfy the new paired checks.
