# SpringBoard startup goal

The near-term proof is a paired, reproducible trace of the original SpringBoard launcher entering the framework's `_SBSystemAppMain` and completing an observable startup operation. The next useful checkpoint is to return from its first logging call and reach the initial autorelease pool. Record which instructions ran from the original images, which calls used project implementations and the first unsupported operation. A replacement main or a test printing a marker alone cannot establish this.

## Baseline on December 14, 2026

The [cache probe](../cache/README.md) reads the launcher and resolves the framework export as data. The [property workload](properties.md) executes 1,242 selected accessor bodies in linked copies on proxy objects. Both profiles passed. Neither test enters the original launcher or SpringBoard framework startup. The read-only cache layout still needs a loader path for code, data references and image initialization.

## First calls to cover

This is a static trace from the private iPhone13,1 build 24A446 inputs. The host confirmed the launcher's `LC_MAIN` offset with `otool -l` and the sole branch to the import stub with `otool -tvV`. The launcher's pinned hash is in [inventory.py](../cache/inventory.py). The trace follows the framework export and early ARM64 instructions in the shared cache. It does not measure runtime progress.

1. The launcher at file offset 1,384 branches to the stub for `_SBSystemAppMain`. The framework has one initializer offset and one non-lazy category in this build. Check initialization of the required images before assuming entry is ready.
2. The framework entry reads `___stack_chk_guard` through a data reference. Its first direct call targets `_SBLogTelemetrySignposts`. The helper has a once-only path through `_dispatch_once` and returns through `_objc_retainAutoreleaseReturnValue`.
3. The caller uses `_objc_claimAutoreleasedReturnValue` and `_os_signpost_enabled`. Further calls include `_kdebug_trace`, `_objc_autoreleasePoolPush`, `_xpc_transactions_enable` and `_BSSetMainThreadPriorityFixedForUI`. This is a partial call list. Conditional paths and service availability require runtime checks.

The two property-test interpreters define `_dispatch_once`, `_objc_release_x19` and `_objc_autoreleasePoolPush`. Their defined symbol tables lack the two return-value helpers above, the stack guard and the signpost check. A name match alone cannot prove ABI or behavior. An image loaded later may also supply a definition.

## Evidence after entry

Track the first sustained event loop and service check-ins separately from entry. Track the first SpringBoard-produced frame separately from the event loop. Only a successful run on a physical device establishes device support. Keep paired guest tests on Bolt and Apollo and prioritize runtime work by the next unhandled call on this path.
