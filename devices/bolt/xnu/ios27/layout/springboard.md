# SpringBoard startup goal

The near-term proof is a paired, reproducible trace of the original SpringBoard launcher entering the framework's `_SBSystemAppMain` and completing an observable startup operation. Record which instructions ran from the original images, which calls used project implementations and the first unsupported operation. A replacement main or a test printing a marker alone cannot establish this.

## Defaults and the first conditional transaction request

The paired `--sb-defaults` workload extends the relocated prefix to the first 61 instructions of `_SBSystemAppMain` from build 24A446. It runs the three message sends and observes whether the caller takes the branch that requests XPC transactions. The branch runs in a project interpreter. The original SpringBoard process and its event loop have yet to launch.

The [cache reader](defaults_model.py) resolves the class, selector stubs, callbacks, property metadata and registration from SpringBoard and SpringBoardFoundation. The guest checks the source ranges and preference references against the read-only mapping. The [project bindings](libkernel/libs/defaults_lab.c) provide two limited NSObject subclasses with the instance sizes from the cache. They implement only the behavior needed here.

| Message | What runs |
| --- | --- |
| `+[SBDefaults localDefaults]` | A linked copy of the 17-instruction class method returns one local provider per client. The project once helper runs the copied 15-instruction allocation callback. |
| `-[SBLocalDefaults miscellaneousDefaults]` | Both interpreters run the copied 21-instruction callback and reuse the object at byte offset 176. ARM64e runs the relocated 42-instruction getter with a signed stack block. Baseline ARM64 uses a C wrapper with `dispatch_once_f` and a borrowed context. |
| `-[SBMiscellaneousDefaults enableDynamicJetsamLimits]` | The property is a dynamic, read-only Boolean. The registration binds `SBEnableDynamicJetsamLimits` in `com.apple.springboard` to the true Boolean. The test reads the registration as data and supplies the getter with a process-local override. |

Each client runs four passes with the same two objects. The test checks the actual return register and the change in a local counter bound to `_xpc_transactions_enable` on every pass. It never requests system transactions, changes jetsam limits or writes preferences.

| Local override | Getter | Transaction requests on this pass |
| --- | ---: | ---: |
| Absent | 1 | 1 |
| False | 0 | 0 |
| True | 1 | 1 |
| Removed | 1 | 1 |

Each pass checks the ownership of both providers before and after the inner pool drains. The client verifies that both weak references clear on teardown. Additional checks reject unrelated domains and keys, out-of-range values and a setter for the read-only property.

### Paired results for defaults

Each row uses the same guest kernel and RAM disk within a pair. The two builds each ran three clients per boot, two concurrent and one fresh. These are QEMU results only.

| Interpreter | Bolt CPU | Apollo CPU | Bolt passes across both builds | Apollo passes across both builds |
| --- | --- | --- | ---: | ---: |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 boots, 48 clients completed 192 passes and observed 144 transaction requests. The host rejected 304 one-word changes to linked instructions and 2,868 altered transcripts per build. The repeat build matched the interpreters, RAM disks, catalogs and runtime records.

From the fork root with the [paired inputs](../../../../paired-qemu.md), run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-defaults
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-defaults
```

The paired runner includes the test in `--startup`. Private outputs stay under `storage-lab/pac-kernel/apple-sb-defaults` in the lab directory. The host checks the next call against the BaseBoard export and records it in `next-messages.json`. Execution stops before `_BSSetMainThreadPriorityFixedForUI(1)`. Full framework initialization, preference services and transaction behavior remain open.

## First pool reached in a relocated test

The paired `--sb-entry` workload now reaches the first pool on both profiles. It runs inside the project interpreter with copies of instructions from build 24A446. A complete SpringBoard process launch remains unproven.

The [host reader](entry_model.py) checks the launcher's SHA-256, reads `LC_MAIN`, resolves framework exports and checks the hashes of two code ranges. It builds private assembly from the launcher branch, the first 47 instructions of `_SBSystemAppMain` and 17 instructions of `_SBLogTelemetrySignposts`. The launcher branch goes directly to the linked prefix in place of the original import stub. The framework copies keep their internal branches. The linker adjusts nine external control transfers and six pairs of instructions that reference data. This leaves 43 of the 64 framework instructions unchanged. The cache mapping stays read-only.

| Part | Behavior in the test |
| --- | --- |
| Prologue | The copied code saves the arguments and loads a local guard value through an indirect reference. The harness checks the frame before returning. |
| First logging call | The original fast path and once-only branch run. A project callback creates one NSObject proxy through the existing dispatch_once_f implementation. |
| Object return | The [lab runtime](libkernel/libs/entry_lab.c) implements both helpers using the unoptimized ownership paths in [Apple's Objective-C runtime](https://github.com/apple-oss-distributions/objc4/blob/main/runtime/NSObject.mm). An outer harness pool is already active. Nil, unclaimed and claimed returns are checked separately with weak references. |
| Event | The local signpost binding records `SB_STARTUP_PRE_APP_INSTANTIATION` on the first pass. The second pass disables logging. The test checks the event name, empty format, header, payload and trace arguments. No events are sent to system tracing services. |
| First pool | The prefix calls the project's `objc_autoreleasePoolPush` and stores the token. A project epilogue uses and drains that pool, checks the saved frame and returns to the harness. Both passes must finish and the log object must disappear after its last release. |

The guest checks both source digests against its live read-only cache. Independently, the host verifies the final linked instruction words, branch destinations, data bindings and literal values. Altering one bit in each of the 64 framework instructions in each interpreter rejects all 128 variants. The startup controls also reject 2,844 altered transcripts per build. The separate [property checks](properties.md) remain enabled.

### Paired workload

Each row uses the same kernel and RAM disk for Bolt and Apollo. Each boot launches two concurrent clients and a third after they exit. Each client takes both logging paths. These results cover QEMU only.

| Interpreter | Bolt CPU | Apollo CPU | Clients per profile | Pool checkpoints per profile |
| --- | --- | --- | ---: | ---: |
| ARM64 | Cortex-A55 | Cortex-A76 | 3 | 6 |
| ARM64 | max | max | 3 | 6 |
| ARM64e | Cortex-A710 | Cortex-A710 | 3 | 6 |
| ARM64e | max | max | 3 | 6 |

The repeat build produced identical startup assembly, interpreters, RAM disks, catalogs and runtime records. Across both builds, 16 boots and 48 client launches reached 96 pool checkpoints.

From the fork root with the [paired inputs](../../../../paired-qemu.md), run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-entry
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-entry
```

The paired runner includes this mode in `--startup`. Generated code, the input files and results remain private under `storage-lab/pac-kernel/apple-sb-entry` in the lab directory.

## Baseline before the relocated test

The [cache probe](../cache/README.md) reads the launcher and resolves the framework export as data. The [property workload](properties.md) executes 1,242 selected accessor bodies in linked copies on proxy objects. Both profiles passed. Neither test enters the original launcher or SpringBoard framework startup. The read-only cache layout still needs a loader path for code, data references and image initialization.

## First calls to cover

This is a static trace from the private iPhone13,1 build 24A446 inputs. The host confirmed the launcher's `LC_MAIN` offset with `otool -l` and the sole branch to the import stub with `otool -tvV`. The launcher's pinned hash is in [inventory.py](../cache/inventory.py). The trace follows the framework export and early ARM64 instructions in the shared cache. It does not measure runtime progress.

1. The launcher at file offset 1,384 branches to the stub for `_SBSystemAppMain`. The framework has one initializer offset and one non-lazy category in this build. Check initialization of the required images before assuming entry is ready.
2. The framework entry reads `___stack_chk_guard` through a data reference. Its first direct call targets `_SBLogTelemetrySignposts`. The helper has a once-only path through `_dispatch_once` and returns through `_objc_retainAutoreleaseReturnValue`.
3. The caller uses `_objc_claimAutoreleasedReturnValue` and `_os_signpost_enabled`. Further calls include `_kdebug_trace`, `_objc_autoreleasePoolPush`, `_xpc_transactions_enable` and `_BSSetMainThreadPriorityFixedForUI`. This is a partial call list. Conditional paths and service availability require runtime checks.

The two property-test interpreters define `_dispatch_once`, `_objc_release_x19` and `_objc_autoreleasePoolPush`. Their defined symbol tables lack the two return-value helpers above, the stack guard and the signpost check. A name match alone cannot prove ABI or behavior. An image loaded later may also supply a definition.

## Evidence after entry

Track the first sustained event loop and service check-ins separately from entry. Track the first SpringBoard-produced frame separately from the event loop. Only a successful run on a physical device establishes device support. Keep paired guest tests on Bolt and Apollo and prioritize runtime work by the next unhandled call on this path.
