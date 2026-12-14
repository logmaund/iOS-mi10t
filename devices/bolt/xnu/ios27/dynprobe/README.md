# Authenticated ARM64e library calls under emulated XNU

New shared XNU runs use [both QEMU profiles](../../../../paired-qemu.md). The earlier single-machine measurements below describe the original experiments. The paired checks require fresh profile-specific logs.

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

## Library initialization under XNU

The startup suite runs four project-owned C constructors in two additional ARM64e libraries. The [read-only cache study](../userspace/README.md#shared-cache-mappings-and-startup-metadata) found a two-library cycle and 14 initializer offsets in the iOS startup dependencies. The new test uses the same offset format and models that kind of cycle with a small graph. Apple libraries remain outside the executable test.

[constructors.c](constructors.c) provides two ordered functions per library. Each writes its own console marker and changes a private state word. [startup.py](startup.py) checks the linker's [initializer offset sections](https://github.com/apple-oss-distributions/xnu/blob/main/EXTERNAL_HEADERS/mach-o/loader.h), compares their order with dyld_info and checks each target against its library's code section. These checks use Apple's [initializer validation](https://github.com/apple-oss-distributions/dyld/blob/main/common/MachOAnalyzer.cpp) as a reference.

[The guest](startup.h) verifies both library builds before the first call. It reads each peer dependency from the Mach-O load commands. Each mapping starts read-only. Only the code page becomes executable, and a separate private page holds writable state. The guest follows the two direct dependencies in their checked order, skips links to an active image and revisits both roots after completion. It checks each constructor's result and stores the two completed values in order on the app's binding page before making it read-only.

[The app](app.c) validates the combined value after its existing 212 field checks. Beta then Alpha gives 3412 and exit 57. Alpha then Beta gives 1234 and exit 58. The same executable, interpreter and libProbe are used in all cases. The table gives guest exit codes. The final three rows are expected early stops.

| Project library configuration | Execution observed | QEMU max | Cortex-A710 |
| --- | --- | ---: | ---: |
| Alpha depends on Beta | Beta then Alpha | 57 | 57 |
| Alpha and Beta depend on each other | One back edge, Beta then Alpha | 57 | 57 |
| Beta depends on Alpha | Alpha then Beta | 58 | 58 |
| Missing Beta | No constructors | 124 | 124 |
| Alpha build in Beta's place | No constructors | 125 | 125 |
| Beta's second constructor stores the wrong value | Both Beta steps, no Alpha or app entry | 128 | 128 |

The project loader uses a fixed build plan, handles one peer per library and exports no system services to the fixtures. The state values and app handoff are specific to this test. The experiment leaves real dyld startup order, shared-cache execution, Objective-C registration and hardware compatibility open.

## Objective-C class startup and message dispatch

The [read-only inventory](../userspace/README.md) found 23 launchd imports supplied by libobjc.A and libobjcMsgSend across 134 binding sites, including 86 authenticated sites. Its dependency walk also counted 70 non-lazy class list entries. The imports include objc_msgSendSuper2, class_createInstance, objc_retain and objc_release. These counts describe the iOS files. The test below runs only project-owned code.

[classes.m](classes.m) defines BoltRoot and BoltChild without Foundation. Clang emitted three class message sends and one super send. [The project runtime](class_runtime.c) handles just these two classes, their class-level +load methods and the two integer selectors. The test requests the child first and revisits both classes. It checks that each +load runs once in [superclass-first order](https://github.com/apple-oss-distributions/objc4/blob/main/runtime/objc-loadmethod.mm). It then calls a root method, an override that calls super and an inherited method. The counters require three ordinary sends, one super send and one inherited lookup.

[The host checker](class_probe.py) compares the five method implementations with dyld_info, checks their type encodings, class and metaclass links and verifies the generated message calls in the disassembly. The three project library variants share the same layout. [The guest loader](class_loader.h) checks the fixture against this fixed plan and prepares 18 plain and 13 authenticated data references. The code page is never writable. The three metadata pages become read-only before class registration. The separate data page stays writable for class references and test state.

| Class library on the RAM disk | QEMU max | Cortex-A710 | Observation |
| --- | ---: | ---: | --- |
| Original | 57 | 57 | Both classes loaded once and the override returned 5 |
| Different override | 59 | 59 | Same app and interpreter, override returned 7 |
| Wrong child state | 133 | 133 | Stopped after +load, before the three sends |
| Absent | 130 | 130 | Stopped before class registration |
| Unrelated project library | 131 | 131 | Stopped before class registration |

All ten guests returned to the shell. The checker verified five packages and rejected 168 altered reports. A clean rebuild reproduced the executable, interpreter and libraries byte for byte. Logs and the build summary are in storage-lab/pac-kernel/objc/full in the private lab.

The class-only suite is specific to these two compiled classes and method signatures. The separate instance test below adds a small allocator and reference counting. The Razer remains on Test 10.

## Instance methods and automatic reference counting

The object suite runs [a client compiled with Clang ARC](lifetime.m) on the same two QEMU CPU models. The client uses strong local variables and calls Objective-C instance methods. The host compiles it at `-O0` to retain observable ownership transitions. It checks the object file for seven message sends and one retain, and the linked library for six strong stores, two allocation calls and four checkpoints. The [Clang ARC specification](https://clang.llvm.org/docs/AutomaticReferenceCounting.html) describes the ownership operations used here.

[The fixture runtime](object_runtime.h) provides class_createInstance, objc_retain, objc_storeStrong and objc_release for this client. It tracks one root and one child on separate private 16 KiB pages. XNU supplies the mappings and releases them on the final reference. The allocator verifies zero-initialized state. [The host](class_probe.py) checks the position and width of the class pointer and integer field, eight method implementations, and 41 metadata references including 15 authenticated references.

The success case checks independent instance values, inherited methods, a child override calling super, and a message to nil. It exercises the override through a root-typed variable after the original child variable has been cleared. The guest checks the following counts and requires successful unmapping before reporting each final release.

| Checkpoint | Root owners | Child owners | Cumulative releases | Pages freed |
| --- | ---: | ---: | ---: | ---: |
| Second child owner acquired | 1 | 2 | 0 | 0 |
| Original child variable cleared | 1 | 1 | 1 | 0 |
| Root variable cleared | 0 | 1 | 2 | 1 |
| Last child variable cleared | 0 | 0 | 3 | 2 |

| Library variant | QEMU max | Cortex-A710 | Observation |
| --- | ---: | ---: | --- |
| Original | 57 | 57 | Instance override returned 5 |
| Changed override | 59 | 59 | Instance override returned 7 with the same executable and interpreter |
| Second allocation declined | 140 | 140 | ARC released the first object on the early return |
| Extra owner held at checkpoint two | 143 | 143 | The check detected the extra reference and ARC cleaned up on return |

The two early stops are intentional. The failure cases inject a refusal in the test allocator or keep an extra local owner. Neither simulates system-wide memory pressure. All eight guests returned to the shell and 212 altered reports were rejected. The summary and serial logs are under storage-lab/pac-kernel/objects/full.

The fixture supports two live instances with scalar state and at most two owners per instance. It is single-threaded and has no general-purpose Objective-C allocator, dealloc methods, weak references, autorelease pools or Foundation. It runs project code only. No phone was used for this test.

## Weak references, nested autorelease pools and destruction

The [pool client](pools.m) uses Clang ARC, three weak variables and two nested autorelease pools. The test helper retains each object once and schedules that release in the current pool. The client clears both original strong variables. It moves one weak variable from the child to the root before either object is destroyed. The [project runtime](pool_runtime.h) checks each object's owner count and the pending pool releases at the boundaries.

The root class defines a [compiled Objective-C dealloc method](classes.m) that both objects use. It reports the last integer value while the object is still mapped. The test requires exactly one call per object, child first, then root. After each call the runtime clears the corresponding weak variables and unmaps that object's page. The normal run verifies that both weak variables targeting the root remain usable after child destruction. It checks all three for nil after the outer pool drains.

| Variant | QEMU max | Cortex-A710 | Observation |
| --- | ---: | ---: | --- |
| Original | 57 | 57 | The child and root were destroyed at their respective pool boundaries |
| Changed override | 59 | 59 | Calling through a weak variable returned 7 in place of 5 |
| Strong owner held | 57 | 57 | The child remained callable after the inner pool drained until its owner was cleared |
| Early return | 150 | 150 | Returning from inside both pools drained them in order and released both pages |

The early return is intentional. All eight guests returned to the shell. The test checks two pushes and pops, three weak registrations, one reassignment, three cleared weak variables, three weak variable cleanups and balanced reference counts. The host checks all 42 metadata references, including 15 authenticated references. It verifies the generated pool and weak reference calls against the expected fixture layout. The checker accepted the eight original reports and rejected 250 altered ones. Logs are in storage-lab/pac-kernel/pools/full.

This subset of the [Clang ARC operations](https://clang.llvm.org/docs/AutomaticReferenceCounting.html) uses fixed storage for two objects, three weak variables and two pending releases on a single thread. It tests ordinary returns with exceptions disabled for this client. It does not implement thread-safe weak references, exception unwinding, a general Objective-C runtime or Apple frameworks. The iOS files remain data-only inputs.

## Two threads sharing one Objective-C object

The [thread client](thread_client.m) uses one weak slot and two ARC strong locals, one on each thread. The worker takes ownership before the main thread releases its original reference. Both participants then use a weak load for every update. Seven barriers, spaced 64 updates apart, require both threads to advance through the loop. Each participant reads the final value via a child override that calls its superclass.

The [thread runtime](thread_runtime.h) uses the project's XNU bsdthread interface with a typed ARM64e entry function. It checks for distinct thread IDs. A single lock protects temporary strong references, the final reference transition, the shared weak slot and the counter updates. At zero owners the runtime clears the slot while holding the lock. It then calls the compiled dealloc method outside the lock and releases the instance page. Both participants check that the weak load returns nil after the final releases. The worker stack remains mapped until the short-lived test process exits.

| Final release schedule | QEMU max | Cortex-A710 | Observation |
| --- | ---: | ---: | --- |
| Worker last | 57 | 57 | Worker ran dealloc |
| Main last | 57 | 57 | Main thread ran dealloc |
| Either thread last | 57 | 57 | One dealloc and two nil reads |
| One update deliberately omitted | 173 | 173 | Both readers saw the short count and the check rejected it after cleanup |

Each complete run required 1,024 updates, 1,026 successful weak-to-strong loads including both initial local owners, and 1,027 releases including the original allocation. The negative case required exactly 1,023 updates. All eight guests returned to the shell and the checker rejected 254 changed reports. Repeating the unordered case twice per CPU model gave four more successful boots with the same EFI file. The logs are in storage-lab/pac-kernel/threads/full in the private lab.

XNU reported one processor in each guest. This test exercises interleaving on one processor with two threads and a fixed class layout. It leaves simultaneous multicore execution and weak reads during the final release unverified. The next suite tests overlapping pools with thread-private objects. No iOS library ran and neither phone was connected to the test.

## Concurrent autorelease pools and thread-local storage

Both XNU threads run the same [ARC client](tls_client.m). Each holds two nested autorelease pools open until the other reaches the same point. Each pool owns a pending release for a different object. After clearing its strong locals, the client calls methods through weak variables and checks that each becomes nil when its pool drains.

Clang emits a [C11 thread-local variable](tls_storage.c) with one 24-byte [Mach-O descriptor](https://github.com/apple-oss-distributions/xnu/blob/main/EXTERNAL_HEADERS/mach-o/loader.h) and a 112-byte initial template. The host checks the section types, bytes, resolver reference and compiled accessor. On first access the [test resolver](tls_runtime.h) copies the template into one of two blocks selected by XNU thread ID. The test checks distinct addresses, per-thread values, the owner of every destruction and the order of all four deallocations. After both threads finish using their pools, the main thread reads back every byte of both cleared blocks.

| Case | Required outcome |
| --- | --- |
| main | Main drains its inner pool first and its outer pool last |
| worker | Worker drains its inner pool first and its outer pool last |
| race | Either thread can drain first at each level |
| foreign | Both threads reject the other thread's inner token before either can drain |
| early | Worker returns inside both scopes and drains both before main calls its objects again |

All five cases returned the expected exit code 57 and reached the shell on both QEMU max and Cortex-A710. An additional boot of the unchanged race image passed on each model. The checker rejected 310 edited reports and four separate changes to the descriptor or template in copies of the project library. The logs and summary are in `storage-lab/pac-kernel/tls/full` in the private lab.

The resolver supports this one descriptor and these two threads. Cleanup is explicit on ordinary returns. The test does not cover thread cancellation, exceptions, automatic TLS destructors, dynamic library unloading or simultaneous multicore execution. Only project classes and runtime functions execute in this test. The iOS inputs remain read-only on the Mac.

## Thread exit, TLS destructors and the last strong reference

The [C++ client](exit_storage.cpp) accesses two function-local `thread_local` objects twice on each thread. Clang emits two object descriptors, two initialization guards and calls to `_tlv_atexit`. The [fixture runtime](cleanup_runtime.h) accepts two registrations per thread. It checks [reverse destruction order](https://eel.is/c++draft/basic.start.term), the thread ID and a per-thread value, then clears the entire block including the callback pointers.

The [worker entry](worker.h) handles cleanup when its function returns, including an early return. The inner destructor drops a pending strong reference. Once both callbacks finish, the worker publishes its result and asks XNU to reclaim the 80 KiB stack allocation during termination. The main thread checks that the same read/write permission request that succeeded before creation now returns `ENOMEM` on each of the five pages. The main thread's callbacks run at the fixture boundary before the result goes back to the interpreter.

The [ARC client](cleanup_client.m) reads one shared weak slot while the worker releases its owner. The [shared runtime](thread_runtime.h) serializes [weak promotion](https://clang.llvm.org/docs/AutomaticReferenceCounting.html) and the final reference transition under one lock. It clears the slot before invoking `dealloc` outside the lock. Each round checks the instance value, final thread ID, one destruction, a subsequent nil read, and exact reference counts before reusing the slot.

| Case | Rounds per boot | Required outcome |
| --- | ---: | --- |
| promote | 128 | The reader keeps the object callable after the worker releases it, then destroys it |
| release | 128 | The worker pauses inside dealloc until the reader sees nil |
| race | 128 | The last arrival at the barrier alternates. Either operation may win once both are ready |
| early | 1 | The worker returns early, its TLS destructor releases the object, and the reader sees nil during dealloc |

All four cases returned 57 and reached the XNU shell on both QEMU max and Cortex-A710. Two more boots of the unchanged race image per CPU brought the total to 12. Across six unordered runs, one weak load acquired the object and 767 returned nil. The forced cases exercised each outcome 256 times, plus two early returns. The checker rejected 288 altered reports and ten changes to copies of the TLS descriptors or template. Logs and hashes are in `storage-lab/pac-kernel/cleanup/full` in the private lab.

The worker uses a fixed stack and two TLS registrations for one project library. The main thread returns to the interpreter. The fixture does not handle arbitrary thread counts, cancellation, exceptions or destructor registration during teardown. The guest reports one processor, so these runs exercise interleaved threads. Neither a phone nor Apple's iOS user libraries participate.

## Reproduce on the development Mac

Use the [ARM64e kernel build and matrix reference](../pac-kernel/README.md), the existing [iOS inspection inputs](../userspace/README.md), and the local Apple and LLVM toolchains. From this directory run the commands below. The test starts the pair of QEMU models concurrently per case. The existing guest root builder emits Mac SDK warnings while cross-compiling.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
py="$lab/.venv/bin/python"
"$py" -Bu test.py "$lab"
"$py" -B controls.py "$lab"
"$py" -Bu test.py --relay "$lab"
"$py" -B controls.py --relay "$lab"
"$py" -Bu test.py --startup "$lab"
"$py" -B controls.py --startup "$lab"
"$py" -Bu test.py --objc "$lab"
"$py" -B controls.py --objc "$lab"
"$py" -Bu test.py --objects "$lab"
"$py" -B controls.py --objects "$lab"
"$py" -Bu test.py --pools "$lab"
"$py" -B controls.py --pools "$lab"
"$py" -Bu test.py --threads "$lab"
"$py" -B controls.py --threads "$lab"
"$py" -Bu test.py --tls "$lab"
"$py" -B controls.py --tls "$lab"
"$py" -Bu test.py --cleanup "$lab"
"$py" -B controls.py --cleanup "$lab"
```

The private output directory is storage-lab/pac-kernel/dynprobe/full. It contains summary.log, eight serial logs, the generated layout and the fixture images. [controls.py](controls.py) checks the files in each of the four packaged disks, verifies each original report and rejects 84 altered reports. Rebuilding the prior static test with the shared RAM disk helper reproduced its original SHA-256.

The relay suite saves its separate summary and ten serial logs in storage-lab/pac-kernel/relay/full. The five packaged images passed verification and 122 altered reports were rejected.

The startup suite saves its six packages and twelve serial reports under storage-lab/pac-kernel, with summary.log under startup/full. All twelve guests returned to the project shell. The checker rejected 228 altered reports, including swapped steps, duplicate calls and incorrect exit codes. A separate rebuild reproduced the app, interpreter and five constructor libraries byte for byte.
