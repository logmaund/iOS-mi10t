# SpringBoard startup goal

The near-term proof is a paired, reproducible trace of the original SpringBoard launcher entering the framework's `_SBSystemAppMain` and completing an observable startup operation. Record which instructions ran from the original images, which calls used project implementations and the first unsupported operation. A replacement main or a test printing a marker alone cannot establish this.

## Swift runtime availability

The [runtime audit](swift_runtime_audit.py) uses the validated `4501f22` roots and saved `dce9559` replay. No compatible provider can be loaded through either current guest interpreter. There is no guest build in this step.

* The [ARM64 linker](../../usb-log/multi/linker.c) resolves a fixed set of fixture install names. The [ARM64e loader](../dynprobe/loader.c) and [startup reader](../dynprobe/startup.h) load the Probe, Alpha and Beta fixtures. Recognizing a dependency name in a fixture does not provide its implementation. The embedded binaries checked in both roots have no Swift provider. No local Swift runtime source build with a guest-compatible target and dependencies was found.
* The 24A446 arm64e cache has both Swift exports. Swift Core directly requires libc++, libSystem, libobjc and libswiftPrespecialized. The guest maps the cache as read-only data. A normal native load would need a compatible loader, dependency initialization and the real metadata registration machinery. Image identity, platform checks and pointer authentication must remain intact. The saved UIKit class prefix stops before this sequence. No native resolver call or initializer return has been observed.
* The installed Command Line Tools `swift-5.0/iphoneos` arm64 library exports `swift_getWitnessTable` but lacks this control's `swift_conformsToProtocol2` import. It has six direct loads including Foundation and CoreFoundation. It cannot satisfy this control unchanged, nor does the guest supply those libraries. The separate Xcode SDK query stopped at the license prompt. No agreement or toolchain selection was changed.
* The Mac control compiles [a resilient protocol](WitnessContract.swift) and [a separate client](WitnessClient.swift) using the active Command Line Tools. Its client calls the witness accessor and its library performs dynamic lookup. The conforming type dispatches, an unrelated type with a matching method is rejected, and repeated lookup still works. This is host-only evidence. The two guests' saved startup traces and compositor frames are rechecked separately.

The smallest next guest test is to establish normal dependency loading for a self-authored iOS-target client and one ordinary dylib using the target's real system libraries. Verify the client and dylib's actual install names and dependency closure first. Once a trusted matching Swift provider and its dependencies can load normally, run the same two-module control with native image registration and reject the unrelated type on both profiles. UIKit still requires the actual registered UIKit and AnimationKit type metadata and resilient witness lookup. No fixture can confer that identity.

After storage preflight, run from this folder in a fresh host-only stage with the project lock held.

```sh
set -eu
umask 077
lab="$HOME/.local/share/bolt-xnu"
stage="$(mktemp -d "$lab/storage-lab/pac-kernel/apple-sb-runtime-audit.stage.XXXXXX")"
swiftc -print-target-info > "$stage/compiler.json"
swiftc -Onone -enable-library-evolution -module-name WitnessContract -emit-library -emit-module -emit-module-path "$stage/WitnessContract.swiftmodule" -Xlinker -install_name -Xlinker @rpath/libWitnessContract.dylib -o "$stage/libWitnessContract.dylib" WitnessContract.swift
swiftc -Onone -I "$stage" -L "$stage" -lWitnessContract -Xlinker -rpath -Xlinker @executable_path WitnessClient.swift -o "$stage/client"
"$stage/client" > "$stage/host.log"
"$lab/.venv/bin/python" -Bu swift_runtime_audit.py "$lab" "$stage"
```

## Swift witness lookup audit

The [read-only audit](swift_witness_audit.py) checks the 24A446 UIKit `__swift5_proto` list and the type and protocol indexes against the pinned registration caller. Of 2,367 records, exactly one names this definition type directly. It matches the exact AnimationKit protocol descriptor and the caller's conformance descriptor at `0x1865dcc58`. A second independent direct protocol pair resolves. Swapping the type or protocol and omitting the record from the search produce no match. These are file-level queries. There is no attempted Swift dispatch or runtime failure injection.

The on-disk conformance uses resilient requirements and has no ready table pattern. The lazy slot is empty. The original slow path requests `swift_getWitnessTable` at `0x18492e010`. The symbol resolves to `0x181cb76a4` in the *file* inventory. Neither guest root links a Swift provider. The original cache is a read-only data mapping in [resolver.c](../userspace/resolver.c). Its contents do not supply executable targets. The actual class prefix still stops at word 39. The call to resolve the table is downstream of real type accessor execution, which also remains unverified. No new UIKit entry, registration return or Apple frame is implied.

The missing prerequisite is a supported, initialized Swift runtime with the actual linked and registered UIKit and AnimationKit metadata. This audit creates no witness, invokes no accessor, and changes no dispatch, protection or loader behavior. The paired replay reuses the validated `4501f22` profile EFI images and read-only cache disk. It checks the existing layout traces, lifetime tests and all five guest compositor captures per boot against that checkpoint.

After storage preflight, from this folder use a fresh audit stage with the project lock held.

```sh
lab="$HOME/.local/share/bolt-xnu"
stage="$(mktemp -d "$lab/storage-lab/pac-kernel/apple-sb-witness-audit.stage.XXXXXX")"
"$lab/.venv/bin/python" -Bu swift_witness_audit.py "$lab" "$stage"
"$lab/.venv/bin/python" -B colour_reference.py "$stage"
```

## AnimationKit registration

Run `--sb-animation-registry` for an instrumented check of the type association on the Home-view class initialization path. The last executed relocated `+[UIView initialize]` prefix still ends at the name load (word 39). The guest interprets the subsequent color store. The [read-only analysis](animation_model.py) links the original tail branch (word 51) to the UIKit helper at `0x18492df98`. No native continuation, helper return or Home instance initialization is claimed.

The helper obtains the AnimationKit registry metatype (Swift self in x20) and the UIKit definition metatype (x19 then x0). It requests the witness table for the definition’s conformance to `AnimationKit.PlatformAnimationHostDefinition` (result needed in x1). The source checks follow both descriptor backlinks and match all three resilient requirement references. The on-disk witness cache is empty. The accessor needs `swift_getWitnessTable` at `0x18492e010` after obtaining the real type metadata through `objc_opt_self`. Neither native accessor nor Swift runtime was run. A conformance descriptor cannot serve as a witness table.

The entire pinned setter at `0x19f1e3b68` checks the first slot, returns when occupied, otherwise stores the two arguments. It calls no compositor or service, performs no retain, and has no replacement path here. This finding covers registration only. The [guest model](libkernel/libs/animation_registry.h) records a typed association in test storage while the cache is mapped. It rejects the wrong receiver, definition, protocol or missing conformance before modeling the first write. A second request leaves the binding intact. The test checks the binding after leaving the caller and discards it before unmapping. Neither an actual host nor a witness pointer is manufactured. All saved pixels come from the guest compositor.

From this folder use the [paired inputs](../../../../paired-qemu.md) and a fresh stage after storage preflight, with the project lock held.

```sh
lab="$HOME/.local/share/bolt-xnu"
stage="$(mktemp -d "$lab/storage-lab/pac-kernel/apple-sb-animation-registry.stage.XXXXXX")"
"$lab/.venv/bin/python" -Bu - "$lab" "$stage" --sb-animation-registry <<'PYTHON'
import os, sys
from pathlib import Path
from controls import verify
from test_layout import options, run
os.umask(0o077)
lab, _, *features = options([sys.argv[0], sys.argv[1], sys.argv[3]])
stage = Path(sys.argv[2])
run(lab, stage, *features)
verify(lab, stage, *features)
PYTHON
"$lab/.venv/bin/python" -B colour_reference.py "$stage"
```

## UIKit color storage

`--sb-colour-store` continues from `d657e3b`. The next initialization call is independent of the color space. The [source checks](root_model.py) identify the tail target at word 51 of `+[UIView initialize]`. It starts a new metadata request with zero in the argument register and registers an AnimationKit platform animation host definition. No color parameter is passed. The verified reader occurs later in `-[UIView drawLayer:inContext:]`.

The relocated class prefix still runs through its name load at word 39. The [guest interpreter](libkernel/libs/colour_store.h) takes this operand and reads three original instructions at words 40–42 from the read-only 24A446 cache. The call uses the [local extended-sRGB implementation](libkernel/libs/extended_srgb.h). The following address calculation and store transfer the single Create reference into isolated storage. Its modeled address must match the original destination. No Apple global changes.

A separate eight-instruction slice from drawing words 53–60 loads the same address and passes the resulting identity to both fill and stroke calls. The guest supplies local color bindings in the context argument register. Each retains its reference. After the owning slot clears, both readers still convert extended values. After fill releases, stroke still works. The last release disposes the color space once. Reads before creation or after disposal, the wrong address, an unknown name and repeated initialization all fail the diagnostic. Duplicate prevention is a harness invariant. The reference counts describe guest ownership. On this Mac even an explicit Core Graphics retain left the reported count of the named space unchanged, so the host counts cannot establish Apple’s internal retention strategy.

The checks cover these exact instruction ranges. They do not run a complete UIKit initialization, invoke the AnimationKit tail, construct a Home view or enter live drawing. The constructor and graphics bindings are local. The original creator and drawing methods have no observed normal return. Saved pixels still come from the guest compositor.

From this folder use the [paired inputs](../../../../paired-qemu.md) and a fresh stage after storage preflight, with the project lock held.

```sh
lab="$HOME/.local/share/bolt-xnu"
stage="$(mktemp -d "$lab/storage-lab/pac-kernel/apple-sb-colour-store.stage.XXXXXX")"
"$lab/.venv/bin/python" -Bu - "$lab" "$stage" --sb-colour-store <<'PYTHON'
import os, sys
from pathlib import Path
from controls import verify
from test_layout import options, run
os.umask(0o077)
lab, _, *features = options([sys.argv[0], sys.argv[1], sys.argv[3]])
stage = Path(sys.argv[2])
run(lab, stage, *features)
verify(lab, stage, *features)
PYTHON
"$lab/.venv/bin/python" -B colour_reference.py "$stage"
```

## Extended sRGB

`--sb-extended-srgb` uses the validated `c13efaa` guest path. The [source check](root_model.py) verifies the 24A446 `UIView +initialize` name, constructor, owning store and continuation. The existing relocated UIKit prefix registers teardown and loads the mapped `kCGColorSpaceExtendedSRGB` operand through word 39. Its diagnostic epilogue returns that operand. Both modes keep the same prefix as the baseline.

The [guest handoff](libkernel/libs/root_init.h) passes that exact operand to a [local color space](libkernel/libs/extended_srgb.h). One owned reference lives in a private slot. A reader retains and releases the space. The test clears the owner and checks one final disposal. Wrong constants and missing inputs fail. The color space converts unassociated RGB to and from linear extended sRGB with the same primaries. It uses the signed reflection of the piecewise sRGB transfer, preserves alpha, supports in-place conversion and rejects nonfinite or overflowing results without changing the output. This scope excludes other color spaces and general ICC transforms.

The [Mac comparison](colour_reference.py) compiles the same header into a small host library and compares both directions with Core Graphics for values from −2 through 2 and around the transfer thresholds. The guest separately checks six RGBA conversions, inverse round trips, exact thresholds, signed zero and failure cases.

The guest supplies the behavior of word 40 and a private owning slot. Apple’s constructor, UIKit’s own global store at words 41–42 and the tail call at word 51 remain unexecuted. The original UIKit initializer has no observed normal return. Neither `SBHomeScreenView` nor its controller was constructed. The earlier [controller provenance findings](#application-controller-provenance) still apply. All saved pixels come from the guest compositor.

From this folder use the [paired inputs](../../../../paired-qemu.md) and a fresh stage after storage preflight, with the project lock held.

```sh
lab="$HOME/.local/share/bolt-xnu"
stage="$(mktemp -d "$lab/storage-lab/pac-kernel/apple-sb-extended-srgb.stage.XXXXXX")"
"$lab/.venv/bin/python" -Bu - "$lab" "$stage" --sb-extended-srgb <<'PYTHON'
import os, sys
from pathlib import Path
from controls import verify
from test_layout import options, run
os.umask(0o077)
lab, _, *features = options([sys.argv[0], sys.argv[1], sys.argv[3]])
stage = Path(sys.argv[2])
run(lab, stage, *features)
verify(lab, stage, *features)
PYTHON
"$lab/.venv/bin/python" -B colour_reference.py "$stage"
```

## Application controller provenance

The [read-only audit](provider_audit.py) uses the validated `c13efaa` guest images, saved traces and local 24A446 cache. No guest is launched. From this folder run

```sh
lab="$HOME/.local/share/bolt-xnu"
"$lab/.venv/bin/python" -B provider_audit.py "$lab"
```

### Where real construction stops

The launch callback sends `_startSystemStatusServerPreApplicationController` at word 26. Within the chain that supplies the controller argument, the first missing real object is `STTelephonyStateProvider`. At status word 287 Apple calls `objc_alloc_init` and stores the result in the SpringBoard field at byte 1744. The [guest launch bindings](controller_model.py) call `lab_st_alloc` there. The [startup harness](libkernel/libs/controller_lab.h) returns the address of its one-byte `st.phone` field. It never enters the provider initializer. The slot is read again at launch words 59–62.

The original SystemStatusServer provider initializer creates a weak table and local queues, checks device capabilities and constructs a `CoreTelephonyClient` with a queue at word 81. It assigns a delegate at word 87. The project already exercises weak tables independently. There is no verified real telephony provider or client in this launch path. No entitlement denial was observed. A cache reference cannot establish which operations would be authorized.

| Stage | Evidence from both saved guest modes |
|---|---|
| Launch words 58 and 63 | The guest takes a 15-pointer storage array and calls the relocated controller routine directly. The original allocation and Objective-C dispatch of `initWithTelephonyStateProvider:` did not run. |
| Controller entry and return | The relocated Apple-derived body ran through its normal return at word 349. The argument handoff and superclass initialization are guest adapters. The saved `controller_returned` flag describes this path only. |
| Required collaborators | The [restriction and monitor bindings](controller_model.py) use shortened helpers ending before original words 32 and 36. The guest supplies monitor and application-library state. Real startup references `SBApplicationRestrictionController`, `RBSProcessMonitor` and `FBSApplicationLibrary`, including installed application enumeration. None was invoked as a live service by this audit. |
| Ownership | The original controller's `dealloc` invokes an assertion handler indicating the object should never deallocate. A disposable proxy would also have the wrong lifetime. |
| Scene delegate and Home | The field at 2360 contains only the partial record. The actual scene delegate initializer never entered or returned. Home allocation still stops at teardown preflight. There was no instance initializer return, release or SpringBoard-drawn frame. |

### Independent display dependency

The [root path](root_model.py) validates that `SBHomeScreenViewController.loadView` sends `initWithFrame:` to `SBHomeScreenView`, a subclass of `UIView`. The saved UIKit base-class initialization trace stops before `CGColorSpaceCreateWithName(kCGColorSpaceExtendedSRGB)`. This is an independent color-space requirement for the real view. It cannot supply the required scene delegate. The audit leaves it unchanged.

## Delegate application context

`--sb-delegate-context` extends `e6c1cbb`. The [host trace](lifetime_model.py) verifies three 24A446 ranges against the unchanged shared cache. In `-[SBAbstractWindowSceneDelegate init]`, a successful superclass initializer leads to `[SBApp applicationController]`. A nil result branches to a diagnostic naming that exact expression. On the non-nil path the delegate claims the object, stores it in the strong field at byte 56, releases the old value and asks for `_pipelineManager`.

The getter reads a local pointer. It makes no service call. SpringBoard’s launch sequence fills that same field at byte 2360 from `-[SBApplicationController initWithTelephonyStateProvider:]`. The existing [provider inventory](controller_model.py) identifies application monitoring and installed-application queries in the producer. The trace establishes the required object and its origin. It does not establish an entitlement requirement.

The [guest observer](libkernel/libs/delegate_context.h) checks the live principal before and after the existing launch callback. The field starts empty. Repeated reads then match the same pre-existing partial record, without changing the principal’s reference count. It rejects a missing or unrelated receiver and a same-type field belonging to the delegate. The final scene check still sees the partial record. The principal is absent after teardown.

The record is storage owned by the [startup harness](libkernel/libs/controller_lab.h). It has no registered Objective-C instance lifetime and cannot be claimed as a real application controller. The observer never supplies a value to the delegate. The ordinary allocation attempt still fails the unbound delegate initializer eligibility check before entry. The Apple delegate initializer and its getter were inspected only. No new application-management implementation ran. UIKit class initialization still runs on guest class proxies. The unbound Home controller teardown method still prevents allocation, so there is no Home instance initialization, release or native frame. Captures come from the guest compositor.

From this folder use the [paired inputs](../../../../paired-qemu.md) and a fresh stage after storage preflight, with the project lock held.

```sh
lab="$HOME/.local/share/bolt-xnu"
stage="$(mktemp -d "$lab/storage-lab/pac-kernel/apple-sb-delegate-context.stage.XXXXXX")"
"$lab/.venv/bin/python" -Bu - "$lab" "$stage" --sb-delegate-context <<'PYTHON'
import os, sys
from pathlib import Path
from controls import verify
from test_layout import options, run
os.umask(0o077)
lab, _, *features = options([sys.argv[0], sys.argv[1], sys.argv[3]])
stage = Path(sys.argv[2])
run(lab, stage, *features)
verify(lab, stage, *features)
PYTHON
```

## Scene assistant lookup

`--sb-scene-assistant` extends `6b20852`. The [read-only 24A446 trace](lifetime_model.py) pins ten ranges. `SBWindowScene.assistantController` asks for `_abstractWindowSceneDelegate`. The inherited `UIScene.delegate` reads offset 24. A missing delegate or one outside the `SBAbstractWindowSceneDelegate` hierarchy leads to `NSAssertionHandler`. The delegate forwards through `_sbWindowSceneContext` and its box’s `object`. The context getter loads a pointer at offset 24 and the setter calls `objc_storeStrong`. No assistant service request occurs in those accessors. A cleared context property and a missing scene delegate have different semantics.

The [guest adapter](libkernel/libs/scene_assistant.h) uses checked message dispatch. It reports a missing or mistyped delegate as an explicit failure. An unchecked send still traps on an unsupported path. The [probe](libkernel/libs/construct.h) separately tests the context on initialized guest proxies. Three `SBAssistantSceneController` values exercise identity, self-assignment, replacement, explicit clearing and final release with zeroing weak references. The cache declares conformance to `SBAssistantSceneControlling`. These proxies supply identity only. No assistant service or delegate is installed.

The scene has no delegate. The runtime cannot yet invoke `-[SBAbstractWindowSceneDelegate init]`, whose pinned prefix includes an `applicationController` query. The valid delegate-to-context path and that query remain unexecuted. The Home controller’s explicit final-method preflight still refuses allocation because its `dealloc` is unbound. The relocated UIKit class initializer runs on class proxies. No Home instance, instance initializer return, final release or SpringBoard-rendered frame is claimed. Captures exercise the guest compositor.

From this folder use the [paired inputs](../../../../paired-qemu.md) and a fresh stage after storage preflight, with the project lock held.

```sh
lab="$HOME/.local/share/bolt-xnu"
stage="$(mktemp -d "$lab/storage-lab/pac-kernel/apple-sb-scene-assistant.stage.XXXXXX")"
"$lab/.venv/bin/python" -Bu - "$lab" "$stage" --sb-scene-assistant <<'PYTHON'
import os, sys
from pathlib import Path
from controls import verify
from test_layout import options, run
os.umask(0o077)
lab, _, *features = options([sys.argv[0], sys.argv[1], sys.argv[3]])
stage = Path(sys.argv[2])
run(lab, stage, *features)
verify(lab, stage, *features)
PYTHON
```

## Controller construction

`--sb-construct` extends `2923c88`. The [construction probe](libkernel/libs/construct.h) enters the normal guest `objc_alloc` with the `SBHomeScreenViewController` class proxy. The [allocator](libkernel/libs/instances.c) counts exits at the missing final method check. The attempt must increment exactly that counter, return nil and leave the live instance count unchanged. If it returns storage, the probe sends `init`, releases a non-nil result and fails this saved expectation. An initializer returning nil owns failure cleanup.

The eight boots ran the inherited UIKit class initializer for the base and subclass. Every attempt stopped at the explicit final-method preflight before storage allocation. No instance initializer returned and no controller release or failure unwind occurred. No SpringBoard frame was drawn. The guest compositor's 40 captures matched the preceding build.

The [read-only trace](lifetime_model.py) checks the whole 66-instruction final method and the 14-instruction direct helper at its first call. The helper reads `_windowScene` at byte 1104, a weak reference in the second weak-layout run. It calls `objc_loadWeakRetained` and tail-calls `objc_autoreleaseReturnValue`. The caller claims the returned object. The guest already had the weak load and claim. This pass supplies the missing autorelease fallback for an already-owned value.

A separate registered weak slot and a guest `SBWindowScene` proxy exercise that exact ownership sequence without inventing a controller. The test rejects a neighboring field and aliased output, checks counts 1, 2 and 3, then checks one claim remains after dropping the original reference and draining the pool. Releasing it must clear the slot. The checked message to a live scene finds only metadata for `assistantController`, the next send on the non-nil path. No code in the actual destructor executed. Neither this ownership test nor a nil scene can establish that the complete teardown is callable.

From this folder use the [paired inputs](../../../../paired-qemu.md) and a fresh stage after storage preflight, with the project lock held.

```sh
lab="$HOME/.local/share/bolt-xnu"
stage="$(mktemp -d "$lab/storage-lab/pac-kernel/apple-sb-construct.stage.XXXXXX")"
"$lab/.venv/bin/python" -Bu - "$lab" "$stage" --sb-construct <<'PYTHON'
import os, sys
from pathlib import Path
from test_layout import options, run
from controls import verify
os.umask(0o077)
lab, _, *features = options([sys.argv[0], sys.argv[1], sys.argv[3]])
stage = Path(sys.argv[2])
run(lab, stage, *features)
verify(lab, stage, *features)
PYTHON
```

## Controller lifetime

`--sb-lifetime` continues from `5f31e4d`. The [host trace](lifetime_model.py) checks six immutable 24A446 instruction ranges and their selector, field, superclass and dispatch references. It runs as part of the paired reference inventory. The following results describe different stages of constructing a controller.

1. The guest allocator runs the relocated UIKit class initializer for the base and subclass. The base has already registered custom teardown, which the child inherits.
2. The allocator checks that the guest can service a final release before handing out storage. The first missing binding was UIKit's `-_objc_initiateDealloc`. The [guest adapter](libkernel/libs/controller_lifetime.h) sets bit 7 of the halfword at offset 8 in the 12-byte flags field starting at byte 376. It sends `dealloc` to the receiver on the initial thread, or queues the unretained context on the guest main lane after a worker's final release. Only the receiver's destructor may dispose of the object.
3. The separate `LabUIFinalizer` class owns its final method. The test checks a live-object rejection, a synchronous and an asynchronous terminal release, cleared weak references, preservation of other flag bits, rejection of duplicate initiation while pending and one final method invocation per receiver. A registered guest executor runs the worker. The guest implementation supplies this behavior. The Apple teardown bodies are inspected as data.
4. The inherited initiation binding now resolves on the real subclass metadata. The next required dynamic target is `-[SBHomeScreenViewController dealloc]` at `0x22553e214`. Only metadata is available for that override. The allocator therefore still returns nil, without substituting a superclass destructor or freeing the object directly.
5. Neither instance initializer ran. The trace shows that `-[UIViewController init]` forwards nil arguments to `initWithNibName:bundle:`. SpringBoard's scene initializer also calls that superclass method on its non-nil path. UIKit then calls its superclass's `init`. These remain later dependencies. The independent UIView color-space stop and guest-composited layout checks are unchanged. There is no SpringBoard-owned view or native Home frame.

Use a fresh stage after the [paired input checks](../../../../paired-qemu.md) and project storage preflight. Run from this folder with the project lock held. The controls verify the completed build in place.

```sh
lab="$HOME/.local/share/bolt-xnu"
stage="$(mktemp -d "$lab/storage-lab/pac-kernel/apple-sb-lifetime.stage.XXXXXX")"
"$lab/.venv/bin/python" -Bu - "$lab" "$stage" --sb-lifetime <<'PYTHON'
import os, sys
from pathlib import Path
from test_layout import options, run
from controls import verify
os.umask(0o077)
lab, _, *features = options([sys.argv[0], sys.argv[1], sys.argv[3]])
stage = Path(sys.argv[2])
run(lab, stage, *features)
verify(lab, stage, *features)
PYTHON
```

## Automatic class initialization

`--sb-auto-init` extends the trait lookup checkpoint `a3102cd`. The [guest runtime](libkernel/libs/auto_init.h) tracks completion separately for each receiver. A recursive lock serializes this allocation path. Callbacks run outside the instance and reference-count locks. The local child inherits the class method. Its first allocation records the parent before the child. Another child allocation and a base allocation leave both completion records unchanged. All three allocations are released. These checks exercise sequential allocation and nested local allocations, without claiming full Objective-C message or concurrent initialization coverage.

The [controller probe](libkernel/libs/trait_lookup.h) calls `objc_alloc` on the class proxy for `SBHomeScreenViewController`. The guest resolves the class method through the 24A446 metaclass tables and invokes the relocated UIKitCore `+[UIViewController initialize]` for the superclass and then the subclass. The inherited path still compares two UIKitCore implementations of `traitCollection`. The probe checks the distinct `loadView` overrides and a missing selector. Two further allocation attempts must preserve initialization order, the two trait queries, the one production weak table and the teardown registrations.

The allocation returns nil. The guest cannot yet dispatch UIKit's `-_objc_initiateDealloc` for the registered custom last release. The guest also lacks the inherited `-[UIViewController init]` and an applicable designated initializer adapter. The test checks those methods against the guest bindings. It does not execute their bodies. No controller owns a view. The independent UIView prefix still stops before extended sRGB creation. The test compositor supplies the captured frames.

All eight boots reached the expected allocation refusal and shell. Bolt ran Cortex-A55 and max in baseline mode. Apollo ran Cortex-A76 and max. Both ran Cortex-A710 and max in experimental mode. The controls rejected 232 modified initialization traces and 5,220 altered boot transcripts. All 40 saved test frames matched `a3102cd` byte for byte.

Run from this folder with the [paired inputs](../../../../paired-qemu.md) and a fresh staging directory under the kernel output directory after checking storage and acquiring the project lock. The controls reuse both compiled variants.

```sh
lab="$HOME/.local/share/bolt-xnu"
stage="$(mktemp -d "$lab/storage-lab/pac-kernel/apple-sb-auto-init.stage.XXXXXX")"
"$lab/.venv/bin/python" -Bu - "$lab" "$stage" --sb-auto-init <<'PYTHON'
import os, sys
from pathlib import Path
from test_layout import options, run
from controls import verify
os.umask(0o077)
lab, _, *features = options([sys.argv[0], sys.argv[1], sys.argv[3]])
stage = Path(sys.argv[2])
run(lab, stage, *features)
verify(lab, stage, *features)
PYTHON
```

## Inherited trait lookup

`--sb-trait-lookup` extends the controller test from `42ea5bf`. The [guest dispatcher](libkernel/libs/cache_dispatch.c) resolves `+[NSObject instanceMethodForSelector:]` with its ordinary inherited method-table search. The [index](cache_lookup.h) decodes the winning compact entry's signed relative offset. The resulting cache address is only used for comparison. It is never called. The image lookup checks the address against mapped executable Mach-O text segments and returns the containing image header. A missing selector returns `LAB_MISSING` with no address.

The [guest probe](libkernel/libs/trait_lookup.h) requires both receivers to resolve `traitCollection` to UIKitCore's `UIViewController` method at `0x184877e48`. It also checks that the subclass overrides `loadView` with SpringBoard's `0x225288150`, distinct from UIKitCore's `0x1848aba94`, and that an absent selector fails. The same relocated `+[UIViewController initialize]` entry runs first on the base class and then on the `SBHomeScreenViewController` class proxy. The subclass path at words 12–34 makes both queries, compares the two headers and returns. The original branch would fail this probe if the images differed. The base weak table remains the same object with one reference.

The guest invokes this inherited class method explicitly. The allocator still reports metadata only. The ordinary runtime must track completion of superclass and subclass initialization and support the controller's designated initialization path before it can construct a controller. The trait getter body, instance ownership, UI rendering by SpringBoard and the separate color-space service are outside this test. The guest compositor still supplies the independent display checks.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-trait-lookup
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-trait-lookup
grep '^ROOTINIT ' "$lab/storage-lab/pac-kernel/apple-sb-trait-lookup/"*.log
```

One build (`apple-sb-trait-lookup`) ran eight boots. Both profiles used the same kernel and disk per pair. The controls reused those outputs. The eight `ROOTINIT` records were checked in order on every boot. All 40 QMP images matched `42ea5bf` byte for byte. Across 96 scenes the guest logged 768 deliveries, 576 transitions and 192 ignored duplicates. Separate host checks rejected 208 initialization mutations, 304 queue mutations and 24 invalid layout pairs.

## Controller weak hash table

`--sb-weak-table` extends `88f04e9` only on the controller side. The [source model](root_model.py) checks the 53-word range containing the base path of `+[UIViewController initialize]` at `0x1848d7f24` and the 15-word Foundation `+[NSHashTable weakObjectsHashTable]` factory at `0x180b21e68` in 24A446. The guest runs the relocated base-class branch through the original global store and tail release. It verifies the mapped Foundation receiver and the original factory's request for `NSConcreteHashTable` with options 5 and capacity 0. The guest supplies the concrete class, initialization, memory management and relocated global. The cache remains read-only.

The [guest table](libkernel/libs/weak_table.h) implements the [weak object collection](https://developer.apple.com/documentation/foundation/nshashtable) used in this probe. It calls `hash` and `isEqual:` on local objects, uses the runtime's weak slots, and releases each temporary strong read. It scans beyond cleared slots so that a collision followed by a release cannot create a duplicate. This single-thread test implementation is limited to eight live members. It does not implement other Foundation table modes or resizing.

The [local control](libkernel/libs/root_init.h) runs before the controller. Duplicate and distinct equal keys count once. A colliding key raises the count to two. Releasing the stored member removes it even while an equal key is alive. The test checks reinsertion across the hole, reuse and an empty table after release. A weak observer confirms that the control table disappears on pool drain.

The controller's separate table has two references before the pool drains and one afterward. Two insertions of a guest `UIResponder` leave one member with retain count one. Releasing it empties the table. The harness clears its test global at the end and verifies table disposal. The allocator requires exactly six additional balanced allocations on the display client.

**Ownership boundary.** This completes the isolated base-class path. The ordinary runtime still cannot initialize or allocate `SBHomeScreenViewController`. Static inspection of its inherited initializer shows the next unsupported lookup, `+[NSObject instanceMethodForSelector:]` for `traitCollection` at `0x1848d7f70` and `0x1848d7f84`. That subclass branch did not run. The independent `UIView` color-space boundary and earlier guest compositor remain unchanged.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-weak-table
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-weak-table
grep '^ROOTINIT ' "$lab/storage-lab/pac-kernel/apple-sb-weak-table/"*.log
```

Two builds, `apple-sb-weak-table` and `apple-sb-weak-table-rebuild`, ran the eight-boot matrix below. All 16 boots emitted the six expected `ROOTINIT` records, including the existing teardown control, in order. All 80 captures matched `88f04e9` byte for byte. Across 192 scenes the guest reported 1,536 deliveries, 1,152 transitions and 384 ignored duplicates. Host checks rejected 320 altered initialization traces, 608 queue mutations and 48 incorrect layout pairs.

## Custom teardown registration

`--sb-teardown` extends the diagnostic at `fd52b2b`. The [guest Objective-C runtime](libkernel/libs/teardown.h) supplies the local equivalent of `_class_setCustomDeallocInitiation`. Its per-process table holds class identities. Registration is idempotent and lookup follows the superclass chain. The [final release path](libkernel/libs/main_objects.h) transitions the count to zero and clears weak slots under the ownership lock. It releases the lock before sending `_objc_initiateDealloc`. A class may defer its `dealloc` send. Retain and release during that interval cannot resurrect the object or restart teardown. See [Apple's lifetime contract](https://github.com/apple-oss-distributions/objc4/blob/main/runtime/objc-internal.h#L346-L403) and [class registration implementation](https://github.com/apple-oss-distributions/objc4/blob/main/runtime/objc-runtime-new.mm#L5692-L5708).

Before the UIKit probes, the display client tests four local objects with the guest method dispatcher. A base instance deallocates normally before registration. A second instance uses the registered callback on its final release. A subclass defers disposal until a later send, checks that its state survives and forwards to its superclass. An unrelated class implements the same callback but never opts in. The checks require two initiations, one deferred subclass teardown, four disposals and balanced allocation counts. Deferred completion is driven by the test. No main-thread scheduling service is implied.

The [source checks](root_model.py) pin the next calls and the [guest](runtime.c) reads their arguments from the mapped 24A446 cache. Both previously isolated UIKit base-class paths now execute the registration call at word 36 against the guest runtime. The diagnostic observes registration on each base and its SpringBoard subclass and verifies the next argument. The following calls are outside the executed ranges.

| Initializer | Last original word | First unexecuted call | Operand |
| --- | --- | --- | --- |
| `+[UIViewController initialize]` | 38 | `+[NSHashTable weakObjectsHashTable]` at `0x1848d7fc0` | Foundation class reference |
| `+[UIView initialize]` | 39 | `CGColorSpaceCreateWithName` at `0x1848d92a4` | `kCGColorSpaceExtendedSRGB` |

The cache remains read-only. These are relocated excerpts with guest class lookup and registration. Neither initializer completes. UIKit instance allocation, Apple's own teardown method bodies and live SpringBoard controller ownership remain unverified. The earlier geometry, lifecycle and guest-compositor tests are independent.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-teardown
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-teardown
grep '^ROOTINIT ' "$lab/storage-lab/pac-kernel/apple-sb-teardown/"*.log
```

Two builds (`apple-sb-teardown` and `apple-sb-teardown-rebuild`) each completed eight boots using the matrix below. All 16 display clients logged the same five `ROOTINIT` records in order. All 80 captures were byte-identical to `fd52b2b`. Across 192 scene passes the event totals stayed at 1,536 deliveries, 1,152 transitions and 384 duplicates ignored. Host checks rejected 272 altered diagnostic traces, 608 queue mutations and 48 invalid layout pairs. The final allocator check includes exactly four additional typed allocations and four frees per display client.

## UIKit class initialization boundary

`--sb-root-init` checks the first missing operation on the path to ordinary SpringBoard view ownership. A passing run means the test observed the expected stop. **The controller did not acquire a view.** The isolated layout and display regression from `8a2dd4b` finishes before this probe starts. Its setup, retention counter, bounds changes and software pixels provide no evidence of ownership in UIKit.

The [guest test](libkernel/libs/root_init.h) first allocates and initializes a supported `UIResponder` proxy through the guest runtime, observes its weak reference clearing after release and verifies the live count. It resolves the metaclass methods inherited by `SBHomeScreenViewController` and `SBHomeScreenView` from UIKit. The guest dispatcher reports metadata only. The allocator refuses both base classes and both subclasses. The test makes no change to eligibility.

For diagnosis only, the [source model](root_model.py) checks 37 words of each UIKit class initializer from 24A446 and validates both external callees against libobjc. The guest separately exercises the relocated base-class paths on the two class records. The guest supplies class lookup via `objc_opt_class`. The original equality branch at word 11 takes the base-class path to word 35. The diagnostic returns the registration argument to the test there, without calling word 36 or resuming initialization.

| Method | Start | Last executed source word | First unavailable call |
| --- | --- | --- | --- |
| `+[UIViewController initialize]` | `0x1848d7f24` | `0x1848d7fb0` | `0x1848d7fb4` |
| `+[UIView initialize]` | `0x1848d9204` | `0x1848d9290` | `0x1848d9294` |

Both calls resolve to `_class_setCustomDeallocInitiation` (Mach-O symbol `__class_setCustomDeallocInitiation`). The guest lacks registration and last-release dispatch to the two UIKit `-_objc_initiateDealloc` implementations. The next ordinary dependency is support for that lifecycle in the guest Objective-C runtime. No class is marked ready here. Normal controller initialization, `setView:`, retention across layout and release at teardown remain unverified. The scene and graphics-context endpoints are unchanged.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-root-init
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-root-init
grep '^ROOTINIT ' "$lab/storage-lab/pac-kernel/apple-sb-root-init/"*.log
```

Two separate builds in `apple-sb-root-init` and `apple-sb-root-init-rebuild` ran eight boots each using the matrix below. All 16 recorded the same four `ROOTINIT` lines after the display regression. The control adds exactly one typed allocation and release to the display client. All 80 QMP frames matched `8a2dd4b` byte for byte. Across 192 scene passes the guest reported 1,536 deliveries, 1,152 transitions and 384 duplicates ignored. Separate host checks rejected 224 altered initialization traces, 608 queue trace mutations and 48 incorrect layout frame pairs.

## Isolated SpringBoard root layout

`--sb-root-layout` measures a layout change on the same guest IOSurface as `c8f1ba9`. Full SpringBoard window ownership remains unverified. The guest class inventory lists both `SBHomeScreenViewController` and `SBHomeScreenView` as metadata only at `+initialize`. The next independent dependency is UIKit class initialization and the controller's actual `setView:` lifecycle. Creating a controller through SpringBoard's own scene startup is still outstanding. The existing UIKit scene prefix stops after word 148. This experiment never asks for a system graphics context.

The [source checks](root_model.py) pin 11 additional method ranges from 24A446, their selectors, field offsets and class references. At the display owner's first queued activation the [isolated receiver test](libkernel/libs/root_layout.h) checks class, method owner and image identity. The relocated SpringBoard `loadView` requests an `SBHomeScreenView`, calls its initializer, supplies the view to the controller and releases its temporary reference. UIKit's `viewIfLoaded`, `_existingView` and `layer` methods read back the same objects. SpringBoard's initializer installs a legibility child. The test requires that child to match the one retrieved by its getter. The guest supplies receiver storage, allocation, superclass adapters, subview attachment, controller retention and backing-layer storage. This verifies the reference chain inside the fixture only.

The test changes the backing layer's bounds width from 375 to 750 with the relocated QuartzCore setter. SpringBoard's `layoutSubviews` reads UIKit bounds and sends the child its new frame. The [guest renderer](libkernel/libs/window_display.c) uses that frame and two fixed colors to expose the layout on the 1125 × 2436 surface. No Apple artwork, icon content or Apple-rendered pixels are present. The [panel verifier](panel_capture.py) checks ordering and both color regions on every row, allowing two scaling-edge pixels. Each boot then completes the existing foreground, paused and resumed checks.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-root-layout
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-root-layout
```

Two builds, `apple-sb-root-layout` and `apple-sb-root-layout-rebuild`, ran the same eight-boot matrix described below. All 16 boots reproduced their profile's two layout captures. The table gives zero-based columns and SHA-256 prefixes of the raw QMP PNG files.

| Profile | Columns changed | Pixels changed | .root-375.png | .root-750.png |
| --- | --- | ---: | --- | --- |
| Bolt | 479–960 including both blended edges | 1,233,920 | `323117be41ed` | `7deb7aa82b13` |
| Apollo | 360–719 | 864,000 | `6d2fac6a24ed` | `953f36c5d5db` |

All 48 visibility images matched the saved queue checkpoint byte for byte. Across 192 scene passes, orientation, binder teardown and event totals remained unchanged at 1,536 deliveries, 1,152 transitions and 384 ignored duplicates. Separate host checks rejected 48 repeated or reversed layout pairs and 608 missing, duplicated or reordered queue trace variants.

## Queued scene lifecycle notifications

`--sb-scene-queue` keeps the `fc3b589` surface, two queued updates and UIKit initializer endpoint. It adds an in-task Mach inbox to the [guest event source](libkernel/libs/runloop.h). After the original three input callbacks, the [pump](libkernel/libs/event_lab.h) leaves the source open. Each subsequent turn of the relocated GraphicsServices `GSEventRun` loop calls the guest mode adapter, which receives one notification via `EVFILT_MACHPORT`. The receiver verifies the serial number in each message and rearms the filter between deliveries. A final empty-queue check precedes teardown.

The [guest adapter](libkernel/libs/scene_queue.h) posts synthetic events and consumes only the received payload. Each scene must receive these eight events in order.

| Delivery | Event | Expected result |
| --- | --- | --- |
| 1–2 | Will enter foreground, did become active | Draw the first frame |
| 3 | Did become active again | Preserve the live surface and cursor |
| 4–5 | Will resign active, did enter background | Defer two redraw requests |
| 6 | Did enter background again | Keep the first frame and deferred count |
| 7–8 | Will enter foreground, did become active | Present the pending second frame once |

The host checks the received event and presentation order, the same three panel states as the visibility test, and the orientation and scene-lifetime regressions. Apple code supplies selected SpringBoard startup excerpts and the relocated GraphicsServices loop and UIKit window and scene methods. The lifecycle event producer, receiver, transition logic and software pixels belong to the guest harness. No Apple scene delegate or system compositor handles these messages. The next independent rendering dependency is a SpringBoard-owned root view and layer tree that can supply content to this existing surface.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-scene-queue
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-scene-queue
```

Two builds in `apple-sb-scene-queue` and `apple-sb-scene-queue-rebuild` completed the same eight-boot matrix each. Bolt used Cortex-A55 and Apollo used Cortex-A76 for baseline ARM64. Both ran Cortex-A710 for ARM64e and max in each mode. The 192 scene passes verified 1,536 queued deliveries, 1,152 transitions and 384 ignored duplicates. The display owner logged all eight notifications in each boot. Each of the 48 panel captures matched the corresponding saved visibility checkpoint byte for byte. Host checks also rejected 608 trace variants with one record removed, repeated or interchanged with its neighbor.

## Foreground and background visibility

`--sb-visibility` keeps the `51249a2` initializer endpoint. The original UIKit scene prefix runs through word 148. The earlier SpringBoard launch excerpts and selected UIKit window, orientation and QuartzCore layer methods remain in the test. The [guest scene adapter](libkernel/libs/scene_visibility.h) supplies the lifecycle transitions and draw scheduling on the existing key window. Apple background policy, graphics-context creation and system scene delivery are outside this workload.

The adapter drains the two normal queued updates. It activates the scene, draws the first frame, resigns active and enters background. Two requests for the pending second frame must leave the queue cursor, paint count, swap count and live IOSurface digest unchanged. Foreground and active events then allow the same window to present the second frame. The scene keeps its coordinate space and weak binder reference through both frames, then tears down normally. Each client exercises four orientations. Only the display owner on its last launch submits pixels.

The [guest software compositor](libkernel/libs/window_display.c) draws the test image. The [host verifier](panel_capture.py) samples the emulator panel using QMP during bounded guest timer intervals. Each boot saves a `.foreground.png`, a `.background.png` and the usual resumed `.png`. The first two must match byte for byte. The right event light changes from muted blue to green on resume, with the left light green throughout. The previous final pixel hash and two-swap checks remain mandatory. A paused surface retains the last frame. There is no system UI covering it and no SpringBoard home screen.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-visibility
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-visibility
```

The local `apple-sb-visibility` and `apple-sb-visibility-rebuild` runs each completed eight QEMU boots. ARM64 used Cortex-A55 on Bolt, Cortex-A76 on Apollo and max on both. ARM64e used Cortex-A710 and max on both. The 16 boots covered 192 scene lifetimes and 48 panel captures. All 303 prior SpringBoard log lines per boot were preserved. Both builds used the same generated Apple instruction sequences as the holder checkpoint.

| Profile | Foreground PNG SHA-256 prefix | Background | Resumed |
| --- | --- | --- | --- |
| Bolt | `ce9692b3101c` | `ce9692b3101c` | `6d80fde8065d` |
| Apollo | `12f2482d98de` | `12f2482d98de` | `74cc04d42d4a` |

The next independent step is to deliver lifecycle notifications through the guest event queue. This workload explicitly sequences them during the frame drain.

## Scene context binder handoff

`--sb-scene-holder` adds exactly words 146–148 of the 24A446 `UIWindowScene initWithSession:connectionOptions:` method. These load the existing binder, pass the scene and call `setContextCreationPolicyHolder:`. The [composition model](composition_model.py) verifies the selector, the 72-byte binder layout, both new source hashes and the tail branch target against the libobjc export.

| Local cache address | Verified behavior |
| --- | --- |
| `0x184975694` | Three scene instructions leading to the setter |
| `0x184fa81ac` | Complete setter moves the scene into the second argument, adds 64 to the binder address and tail-branches |
| `0x180409e7c` | Resolved `objc_storeWeak` export, identified only. The guest supplies its own single-slot lifetime adapter |

The setter registers a weak reference. The separate `permitContextCreationForBindable:` and `_permitContextCreationForBindingDescription:` methods were inspected only. No context request, permission decision or policy response runs in this test. The original initializer stops before word 149. The next call is `+[UIWindow _allWindowsKeepContextInBackground]` at word 151.

The [workspace harness](libkernel/libs/workspace_lab.h) supplies the scene and binder records. It requires a vacant slot, registration of the exact scene at binder byte 64 after coordinate-space installation, a live reference through both frames, and zeroing at teardown before fixture reset. The harness separately drives window creation and its guest compositor still draws the test pixels. No Apple-rendered home screen is claimed.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-scene-holder
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-scene-holder
```

The two local builds in `apple-sb-scene-holder` and `apple-sb-scene-holder-rebuild` produced matching summaries. Each passed eight QEMU boots using Cortex-A55 on Bolt and Cortex-A76 on Apollo for ARM64, Cortex-A710 on both for ARM64e, and max on both for each mode. Across 16 boots the harness checked 192 holder lifetimes. Each boot retained all 300 prior SpringBoard log lines, added three holder summaries and matched the previous final panel PNG exactly.

## Scene coordinate space

`--sb-scene-space` uses the same 24A446 launch path as `--sb-notifications`. The [composition model](composition_model.py) continues the relocated `UIWindowScene initWithSession:connectionOptions:` from word 117 through 145. Five extra pinned ranges cover that continuation, the UIScene settings-scene and effective-settings lookups, and the coordinate-space initializer and bounds getter. The primary scene has no parent or overrides. Its effective settings come from the local FrontBoard record. Unsupported inherited or synthesized settings stop the test.

The [guest adapters](libkernel/libs/scene_space.h) supply a single scene, allocation, NSObject initialization, pass-scoped references and simulated panel geometry. UIKit stores the coordinate space at byte 312. The window adapter retrieves that slot and the relocated bounds getter forwards to the saved settings. Each client checks four orientations and verifies the window frame independently. A missing store, wrong object or unused bounds fails the run.

Execution returns to the harness before word 146. The next scene message at 148 is `setContextCreationPolicyHolder:` on the context binder. The harness still drives window creation separately. The [guest compositor](libkernel/libs/layer_display.h) tests samples in each frame and the [panel checks](panel_capture.py) require two swaps and a reviewed final pixel hash. The visible test pattern is guest-drawn. Neither the SpringBoard home screen nor a system compositor runs here.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-scene-space
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-scene-space
```

Two local builds in `apple-sb-scene-space` and `apple-sb-scene-space-rebuild` produced identical summaries. Each passed eight boots. Baseline ARM64 used Cortex-A55 on Bolt, Cortex-A76 on Apollo and max on both. Experimental ARM64e used Cortex-A710 and max on both. All 16 final PNGs matched the corresponding notification checkpoint byte for byte. Across 192 scene passes, each boot preserved all 297 earlier SpringBoard trace lines and added three coordinate-space summaries. Each build rejected 5,148 altered transcripts.

## User notification center and post-launch services

The `--sb-notifications` workload continues the 24A446 `applicationDidFinishLaunching:` path from word 1179 through word 1246. The [source model](notification_model.py) pins 17 ranges in the local shared cache. The [guest adapters](libkernel/libs/notification_lab.h) provide process-local endpoints. The relocated code retains its conditional branches. Unused message decoding, diagnostic logging and unsupported error paths trap.

### Notification lifetime

The original `SBUserNotificationCenter` initializer receives the existing application controller. The guest checks its identity at byte 8 and the center at application byte 1424. In `start`, the bootstrap adapter checks the name `com.apple.SBUserNotification` and allocates a guest XNU receive right. A local channel copies the original block, preserving its owner and port and re-signing its pointers on ARM64e. Connection and cancellation events exercise the original callback. The latter releases the right via the guest kernel. A second, isolated start receives a failed check-in and must leave its channel empty.

The guest seeds two pending objects and calls `_userNotificationDone:` twice. Each completion must remove its own observer and object. The first leaves the remaining collection intact. The second clears the collection. The original destructor clears the channel, collection and controller in order. There is no live bootstrap registry, external message delivery or notification UI in this test.

### Post-launch service construction

The original `_preparePostDidLaunchSystemServices` installs five services. Offsets below are measured from the SpringBoard application object in bytes.

| Offset | Service | Guest check |
| --- | --- | --- |
| 2208 | SBKeyboardFocusCoordinator | Alternate the DeferringGraph feature flag and check the two-enforcer pipeline on the other path |
| 1280 | SBKeyboardFocusService | Check scene resolver getters, focus controller, service queue and listener activation |
| 2224 | SBKeyboardSuppressionManager | Check the scene manager, dictionary, diagnostic registration and weak slot cleanup |
| 1024 | SBMenuBarSystemService | Check the menu bar entitlement argument and delegate |
| 1072 | SBStateDumpService | Check the distinct state dump entitlement argument and delegate |

The scene store uses the guest application. The resolver forwards the existing system UI scenes slot, including nil. Focus dependencies, listener, queue, diagnostic registration, authenticators and service server use guest stand-ins. No external clients are authenticated. The workload does not implement keyboard input, display a menu or draw the home screen.

The next call at word 1247 is `-[SpringBoard _initializeAndStartObservingDefaultsIfNecessary]`.

### Paired notification results

Two independent builds ran the following pairs with a shared kernel and RAM disk within each pair. Every boot completed three guest clients and each client made four launch passes.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

The 16 boots completed 192 launch passes. Each build rejected 59 altered inputs for this workload and 5,124 altered transcripts. Both builds matched on the guest result lines, catalogs and boot summaries. All panel captures matched the prior alerts workload for each profile.

The first ARM64e attempt stopped before the notification checks. Its interpreter needed 65,672 bytes for symbol strings and the audit buffer held 65,536. The [framework audit](frameworks.h) now reserves 128 KiB for strings and 8,192 entries for defined names. It still checks both bounds. The table above covers the two complete builds after this correction.

### Running the notification workload

From the fork root with the [private inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-notifications
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-notifications
```

The paired runner includes this workload in `--startup`. Inspect `storage-lab/pac-kernel/apple-sb-notifications` for the logs, panel captures, `summary.log` and the `launch_callback` entry in `next-messages.json`.

## Modal alerts and startup deferral

The `--sb-alerts` workload extends `applicationDidFinishLaunching:` from word 924 through 1178 in 24A446. The [model](alerts_model.py) checks 30 original ranges, the selectors, notification names and offsets. The [guest adapters](libkernel/libs/alerts_lab.h) supply collection storage, the notification center, the monitor and synthetic events.

### Presenter and controller

The original application and scene manager getters retrieve the existing scene deactivation manager. The modal coordinator holds that object, installs SpringBoard as its delegate and links the system presenter. The guest checks the foreground flag and exercises the presenter's visibility queries with an empty, occupied and cleared weak table. The application may show a modal alert only while the system presenter is idle in these cases. No alert window is drawn.

| Application offset in bytes | Object | Check |
| --- | --- | --- |
| 784 | SBModalAlertPresentationCoordinator | Deactivation manager, delegate, two sets and diagnostic registration |
| 776 | SBModalAlertPresenter | System role, nil scene, weak table and visibility |
| 2136 | SBAlertItemsController | Existing session, restart manager, application controller and same system presenter |

The alert controller registers for setup completion, call state and three hardware button notifications. The guest checks the five name and selector pairs without delivering any device events. An additional call to each of `localDefaults` and `miscellaneousDefaults` uses the existing providers. Synthetic `suppressAlertsForKeynote` values alternate by pass. The original initializer stores the flag at byte 108. Each client checks 23 local sends, eight miscellaneous sends and 62 claims across four passes.

### Queue and transition checks

Startup adds the `StartupTransition` reason. A separate guest exercise repeats that hold, adds a second reason and releases them in order. Only removing the last reason may request animated queue processing. Removing it again must leave the request count unchanged. The original object queue methods exercise ordered insertion, duplicate handling, membership, removal and draining against separate guest collections.

The guest copies the monitor's transition block, invokes it after initialization and routes the nested block through the main dispatch queue. One delivery uses a live receiver. In a second delivery the test clears the copied weak slot before dispatch. The latter must produce no processing request. The guest checks the registration and delivery boundaries. Actual rendering, live notifications and the downstream queue processor are outside this workload.

The next load at word 1179 is `SBUserNotificationCenter`. Its `initWithApplicationController:` method has not run in this workload.

### Paired alerts results

Two independent builds ran the following pairs with a shared kernel and RAM disk within each pair. Every boot completed three guest clients and each client made four launch passes.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

The 16 boots completed 192 launch passes. Each build rejected 80 altered inputs for this workload and 5,004 altered transcripts. Both builds matched on the guest result lines, catalogs and boot summaries. All panel captures matched the prior policy workload for each profile.


### Running the alerts workload

From the fork root with the [private inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-alerts
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-alerts
```

The paired runner includes this workload in `--startup`. Inspect `storage-lab/pac-kernel/apple-sb-alerts` for the logs, panel captures, `summary.log` and the `launch_callback` entry in `next-messages.json`.

## Authentication policy and observer setup

The `--sb-policy` workload continues `applicationDidFinishLaunching:` from word 680 through 923 of the 24A446 build. The [source checks](policy_model.py) pin 24 more ranges and validate the selector calls, classes, ivar offsets and notification names. The [guest bindings](libkernel/libs/policy_lab.h) supply temporary objects and record calls within a single process.

### Construction and ownership

`SBDefaultAuthenticationPolicy` receives the shared synthetic keybag, existing session controller and restart manager. The relocated getters must return the same three pointers. The preexisting session type selects the model. Passes one through three use an empty journal model fixture because the virtual board has no SEP. Pass four runs the educational initializer with the original keybag argument and records its refresh request. A second assignment of the same model must leave the delegate registration count at one.

| Application slot in bytes | Object | Guest checks |
| --- | --- | --- |
| 696 | SBFUserAuthenticationController | Model, assertion manager, policy, keybag observer and display coordinator |
| 688 | SBFDeviceLockOutController | Thermal and private authentication observer registrations, initial state notification |
| 1496 | SBSecureRenderingViolationHandler | Coordinator setter and getter, including a nil read after manually clearing the weak slot |
| 1720 | SBSoftwareUpdatePasscodePolicyManager | Policy link, map, keybag and completion notification registration |
| 1704 | SBiCloudPasscodeRequirementLockoutController | Policy link, separate map and keybag |

The test checks the assertion manager's two tracker references and captures the diagnostic, sync and display deferral blocks at registration. It validates their owners, flags, invoke targets and temporary weak capture cleanup. The ARM64e check authenticates the stack block’s signed class pointer using its storage address and the discriminator from the original instructions. The baseline check reads the plain pointer. Guest endpoints handle registration only. Unexpected callback delivery fails the run. The guest records timer and secure display requests without scheduling a timer or changing any display policy.

All lock state inputs are synthetic. The harness verifies the two optional policy selectors against the cache without invoking them. It never receives a passcode or accesses a journal, secure hardware, Apple account or update service. Only the initialization path is covered. The original logging payloads, unsupported hardware and nil-dependency error paths trap. The test panels remain unchanged.

In the policy workload the next unexecuted load at word 924 is `SBModalAlertPresentationCoordinator`, followed by a lookup of the scene deactivation manager and `initWithSceneDeactivationManager:`.

### Paired policy results

Two independent builds ran the following pairs with a shared kernel and RAM disk within each pair. Every boot completed three guest clients and each client made four launch passes.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

The 16 boots completed 192 launch passes. Each build rejected 73 altered inputs for this workload and 4,884 altered transcripts. Both builds matched on the guest result lines, catalogs and boot summaries. All panel captures matched the prior preferences workload for each profile.


### Running the policy workload

From the fork root with the [private inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-policy
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-policy
```

The paired runner includes this workload in `--startup`. Inspect `storage-lab/pac-kernel/apple-sb-policy` for the logs, panel captures, `summary.log` and the `launch_callback` entry in `next-messages.json`.

## Local and external defaults, thermal and backlight setup

The `--sb-preferences` workload continues `applicationDidFinishLaunching:` from word 474 through 679 in 24A446. The [source checks](preferences_model.py) pin 18 additional instruction ranges, verify class sizes and selector stubs, and match the local getter to the one used earlier during startup. The [guest bindings](libkernel/libs/preferences_lab.h) keep service state inside the test process.

### Defaults lifetime

The warm-up calls at 476 and 480 send `localDefaults` and `externalDefaults` through the Objective-C dispatcher. The first reuses the local provider. The second uses the cache's singleton getter and allocation callback with a guest once token. Neither warm-up return is claimed. The thermal initializer claims both providers again and stores three lazy children. Each getter runs its original block construction and fast path across the four passes.

| Getter | Owner | Source byte offset | Child | Thermal controller byte offset |
| --- | --- | --- | --- | --- |
| thermalDefaults | SBLocalDefaults | 336 | SBThermalDefaults | 96 |
| securityDefaults | SBLocalDefaults | 264 | SBSecurityDefaults | 104 |
| networkDefaults | SBExternalDefaults | 56 | SBExternalWifiDefaults | 88 |

Each client checks pointer identity, class and retain counts before and after draining its launch pools. The local provider also serves the earlier startup code. Its total reaches 19 sends per client. The new calls account for 20 additional claims and eight unclaimed returns. All four new typed objects are released before client exit. The guests use the project's NSObject lifetime model and empty provider storage. They do not read live preferences.

### Services and the next boundary

The controller initializer stores a guest stand-in for the shared mobile keybag. The original `dataRecoveryRequired` method reads synthetic state. Odd passes skip recovery. Even passes reach a recorder in place of `performDataRecovery`. The guest checks both trace sequences. No real keybag, lock state or recovery data is accessed.

The thermal initializer takes the same scene manager as the face manager from application offset 1440, sets three 32-bit sentinels and installs the controller at offset 2024. The backlight initializer takes a local system service and sets a one-second idle sleep prevention interval. The test checks the weak service slot, empty hash and map handles, and the coordinator at offset 1880. These are local bindings without sensor input, display control or a physical power policy.

In the preferences workload the next instruction at word 680 loads `SBDefaultAuthenticationPolicy`. Its initializer is outside this test. Log emission is disabled in the extended range. Unused logging and nil-initializer error paths trap. The panels remain test output. The full home screen has not launched.

### Paired preferences results

Two independent builds ran the following pairs with a shared kernel and RAM disk within each pair. Every boot completed three guest clients and each client made four launch passes.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

The 16 boots completed 192 launch passes. Each build rejected 38 altered inputs for this workload and 4,764 altered transcripts. Both builds matched on the guest result lines, catalogs and boot summaries. All panel captures matched the prior appearance workload for each profile.


### Running the preferences workload

From the fork root with the [private inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-preferences
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-preferences
```

The paired runner includes this workload in `--startup`. Inspect `storage-lab/pac-kernel/apple-sb-preferences` for the logs, panel captures, `summary.log` and the `launch_callback` entry in `next-messages.json`.

## Appearance events, screenshot services and user sessions

The `--sb-appearance` workload extends `applicationDidFinishLaunching:` from word 305 through word 473. The [model](appearance_model.py) verifies 45 ranges in the private 24A446 inputs. The [guest adapters](libkernel/libs/appearance_lab.h) supply the event stream, objects, layout and service responses used by those instructions.

### Appearance observer

The observer requests the Device, Display and Appearance publisher for the ApplicationSnapshot use case. The original options initializer selects one event in reverse order. Calling the start method again must leave one subscription. A synthetic event passes through the original receive block. The guest copies its captures and dispatches the update on the existing main queue after the receive callback returns. The timestamp must remain unset until the queue drains.

Two launch passes cancel the subscription. One completes normally and one supplies a completion error with logging disabled. The original completion or cancellation path must clear the token and the observing flag. A late event must return false without queuing work. The publisher and date objects are local to the guest.

### Screenshot service

The capturer constructs its snapshotter, remote connection, supplemental capturer, UI service server and screenshot window. The test checks the delegates, root controller, orientation registration, level 1115, transparent background and disabled interaction. The window has no attached scene. The notify queue records a registration. Recap and the optional snapshot backend stay disabled.

The capturer's two original callbacks share a completion flag. The guest copies the blocks, forwards the flag into per-launch storage and supplies the monitor layout and timeout in controlled order. Both callbacks run after the constructor returns. The first must leave the group once and the other must leave the count unchanged. The test checks the requested 500 ms interval without measuring wall-clock scheduling. The bundle lookup accepts exactly one layout element. No screenshots, media writes or live display service requests occur.

| Pass | First callback | Layout elements | Primary ID | User session |
| --- | --- | --- | --- | --- |
| 1 | Timeout | 0 | None | Single |
| 2 | Layout | 1 | lab.visible | Single |
| 3 | Timeout | 1 | lab.visible | Regular multi-user |
| 4 | Layout | 2 | None | Ephemeral multi-user |

### User sessions and legacy services

The session initializer uses the current user manager fixture, the previous restart manager and the application controller. Each pass registers one critical user-switch stakeholder. Repeating the session type query checks the cached user. The shared iPad path stays disabled.

The legacy services once block checks in three names through a local adapter. It allocates three distinct XNU receive rights in the guest task. The original record-copy code installs the port names, size limits and local handler references. Repeating check-in must leave the allocation count unchanged. All three rights are then released. Request handlers remain unimplemented. No external services are registered.

The appearance workload stops before the defaults setup at word 474, starting with `SBDefaults.localDefaults`. The existing guest frames are still test panels. No live home screen is running.

### Paired appearance results

Two independent builds ran the following pairs with a shared kernel and RAM disk within each pair. Every boot completed three guest clients and each client made four launch passes.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

The 16 boots completed 192 launch passes. Each build rejected 95 altered inputs for this workload and 4,668 altered transcripts. Both builds matched on the guest result lines, catalogs and boot summaries. All panel captures matched the prior restart workload for each profile.

### Running the appearance workload

From the fork root with the [private inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-appearance
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-appearance
```

The paired runner includes this workload in `--startup`. Inspect `storage-lab/pac-kernel/apple-sb-appearance` for the logs, panel captures, `summary.log` and the `launch_callback` entry in `next-messages.json`.

## Restart workspace, deferred snapshots and scene manager

The `--sb-restart` workload adds 28 verified ranges from iOS 27.0.1 build 24A446. The [relocation model](restart_model.py) binds the normal return of `SBApplicationController` and continues `applicationDidFinishLaunching:` through word 304. The [guest adapters](libkernel/libs/restart_lab.h) provide local objects and state for the original methods.

### Deferred migration

The two flag reads resolve to the same bytes as the earlier restore setters. Each launch exercises the original application enumeration and selection loops when its flags are set. The three local records represent a system application, an ordinary application and an internal application. Each starts with two scene entries, a launch directory and a container in memory.

| Launch | System flag | Legacy flag | Expected result |
| --- | --- | --- | --- |
| 1 and 2 | Off | Off | All records unchanged |
| 3 | On | On | Two scene predicates followed by three launch directory and container removals |
| 4 | On | Off | Only the system and internal scene entries removed |

The system flush invokes the content type 1 predicate builder. The legacy path tests an empty content type 2 group for system and internal applications. The nonempty group path remains unimplemented and traps. These manifests model deletion in guest memory. They never remove files on either phone or the host.

The controller registers a first-unlock callback with a local provider, stores the app protection and monitoring objects and adds the restriction observer. A second registration must leave a single observer and a single initial update. Three weak references are released before returning the controller. First-unlock delivery and the protection service internals remain outside the test.

### Restart and scene queries

`SBRestartManagerWorkspaceDataSource` runs its two read-only queries against guest lock and switcher objects. The four passes cover both lock states with and without a primary application. The test checks the primary bundle identifier and nil propagation. The manager retains its source, system service and startup controller. The original reason methods add and remove a local pending reason. The pending query must ignore that reason when asked to exclude external reasons. The startup transition is idle. No restart, termination or shutdown is requested.

`SBSceneManager` sets its FrontBoard delegate and enumerates a guest scene. The scene-added callback uses the original handle lookup with two strong map hits, one fallback to the weak map and one miss. The miss takes the legacy registration branch. The face contact expectation manager initializes with the same scene manager. The next unexecuted launch operation is `SBBiomeAppearanceChangeObserver` at word 305. There is no live sensor, diagnostic service or rendered home screen in this test.

### Paired restart results

Two independent builds ran the following pairs with a shared kernel and RAM disk within each pair. Every boot completed three guest clients and each client made four launch passes.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

The 16 boots completed 192 launch passes. Each build rejected 64 altered inputs for this workload and 4,548 altered transcripts. Both builds matched on the guest result lines, catalogs and boot summaries. All panel captures matched the prior button workload for each profile.

### Running the restart workload

From the fork root with the [private inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-restart
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-restart
```

The paired runner includes this workload in `--startup`. Inspect `storage-lab/pac-kernel/apple-sb-restart` for individual logs, panel captures, `summary.log` and the `launch_callback` record in `next-messages.json`.

## Hardware buttons, icon visibility and common startup

The `--sb-buttons` workload extends the previous launch path with 29 ranges from the private 24A446 cache. The [model](buttons_model.py) checks their addresses, content, selectors and ivar offsets. The [guest code](libkernel/libs/buttons_lab.h) provides a local system service server, registration collections, test clients, visibility rules, app records and process information.

The [framework audit](frameworks.h) now reads symbol records in bounded chunks. Both builds exceed the previous 2,048-record scratch buffer. The name table allows up to 4,096 entries and the original string and scratch buffer bounds still apply.

### Button routing

The original `SBHardwareButtonService` initialization uses three distinct local policy objects and registers a delegate. After startup the harness sets and reads back the application controller and checks the Home button consumer mask. It calls the original single-press-up methods for Home, Lock, Volume Up and Volume Down. Each kind first has no registrations. The next call includes three clients with a low priority, disabled delivery or the wrong event mask. The final call adds an eligible client at the requested priority.

The original routing loop decides which client receives the event. The guest checks its kind, event number, priority and destination at a local message endpoint. There are no physical button events, external XPC messages or continuation handlers in this test.

### Application inventory and visibility

The initial load uses the three accepted test records. SpringBoard excludes itself. The harness models one new application and one replacement. The relocated code groups the records, calls a local per-application loader and builds sets of bundle identifiers. The change notification must contain one addition, one replacement and no removals. The controller also registers its memory warning selector.

The launch code registers the original icon preference callback at a local notification center. After the window is key, the harness ignores an unrelated name and posts three matching notifications. Each call copies the rule dictionary and submits a comparison to the guest dispatch queue. A guest pthread runs the relocated comparison block. The guest joins the worker before draining any pending main-queue item. The guest copies stack captures into per-pass storage and assigns the invoke pointers separately so ARM64e can sign them for their new addresses.

| Preferences | Expected hidden set after draining | Main delivery |
| --- | --- | --- |
| Unchanged | Second application | None |
| Swap visibility | First application | One |
| Show both | Empty | One |

The cached set must remain unchanged until the main callback clears it and signals the local restriction observer. A subsequent call to the original hidden-identifier method rebuilds it. The test exercises model changes without rendering icons or changing host preferences.

### Common launch path

The common initialization helper uses an already initialized once token and checks both an absent previous exit and a normal, non-signal exit. The date cache takes a cold and a warm path. The sensitive UI logger feature and store demo mode remain off. The display-layout coordinator stores two separate sets and the local main publisher. The controller stops before word 271 at the deferred migration checks. The outer callback stops before word 210 at `SBRestartManagerWorkspaceDataSource`. These are bounded paths. The home screen and the physical devices remain outside this workload.

### Paired button results

Two builds each booted the four pairs below. Each boot runs three clients with four launch passes per client. The kernel and RAM disk match within each pair.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across the two builds, 16 boots and 48 clients exercised 192 launch passes, 768 local event deliveries and 1,536 empty or unmatched routes. The visibility checks ran 576 worker jobs and 384 main-queue deliveries. Each build rejected 29 altered source ranges, 12 altered metadata fields and 4,428 altered transcripts. The two builds produced identical guest result lines, catalogs and boot summaries. The captured panels matched the previous SplashBoard workload for each profile.

### Running the button workload

From the fork root with the [private 24A446 inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-buttons
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-buttons
```

The paired runner includes this workload in `--startup`. Look under `storage-lab/pac-kernel/apple-sb-buttons` for the boot logs, captures, `summary.log` and the `launch_callback` entry in `next-messages.json`.

## Main display, SplashBoard and scene hosting

The `--sb-splash` workload extends the application controller through word 223 and `applicationDidFinishLaunching:` through word 100 of the private iOS 27.0.1 (24A446) build. The [model](splash_model.py) checks 34 more instruction ranges, including the eight distinct library callbacks. It resolves the inherited initializer on `XBApplicationController`. The [guest adapters](libkernel/libs/splash_lab.h) supply objects, display and process data, collections and local service endpoints. All checks run inside the existing paired launch harness.

### Display and request handling

The relocated `FBDisplayManager` class method enters the inherited `FBSDisplayMonitor` selection loop. The fixture feeds it one configuration per batch, with an external display first. It must select the following main display and return nil when only the external display remains. The same configuration reaches both the launch-request provider and the SplashBoard controller. Orientation notification registration, cleanup and volume maintenance end in local checks with no file operations.

Once the window is key, the harness calls `launchRequestsForApplication:withCompatibilityInfo:defaultLaunchRequests:` on the provider. Each pass tests an empty input and two ordered requests for the visible test app. The phone path uses the earlier controller’s locked bundle lookup. Passes 1 and 3 preserve the supplied sizes. Passes 2 and 4 exercise the classic path without custom insets and use the current landscape or portrait window’s logical size. The guest provides the class and sizing decisions. The original method decides whether to apply the size and which requests to append. No launch image is captured or written.

### Library and scene services

The observer initializer subscribes to placeholder additions and cancellations, application additions, replacements, updates, removals and demotions, and network usage changes. The harness invokes each original block once, synchronously, and checks its owner and argument at a local endpoint. The original loop indexes the three accepted placeholders by bundle identifier. The two lifecycle tables exercise duplicate registration, nil input and removal. The harness checks all nine weak slots are cleared before return.

The scene-hosting singleton takes both first-start and repeated-start paths. Its delegate configures a local listener with the expected domain, service identifier and delegate, then checks support for the modifier selector. The relocated modifier method returns nil for a same-process client, a regular app and an extension with an unrelated bundle type. The eligible extension resolves its containing application, display and window scene, and creates a classic-mode modifier. The guest verifies the resulting display pointer, size and all four fixture corner values.

These are single-threaded guest checks. The listener has no external clients. The test does not exercise live installation changes, real interprocess hosting, tablet resizing, the home screen or physical displays. The next outer launch operation is `SBHardwareButtonService`. The application controller stops before registering for icon visibility preference changes.

### Paired SplashBoard results

Two builds each booted the four pairs below. Each boot runs three clients with four launch passes per client. The kernel and RAM disk match within each pair.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across the two builds, 16 boots and 48 clients exercised 192 launch passes, 384 default requests, 192 classic size changes, 1,536 observer callbacks, 576 placeholder entries and 768 scene modifier queries. Of those queries, 192 produced a modifier. Each build rejected 29 altered source ranges, 12 altered metadata fields and 4,428 altered transcripts. The two builds produced identical guest result lines, catalogs and boot summaries. The captured panels matched the previous SplashBoard workload for each profile.

### Running the SplashBoard workload

From the fork root with the [private 24A446 inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-splash
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-splash
```

The paired runner includes this workload in `--startup`. Look under `storage-lab/pac-kernel/apple-sb-splash` for the boot logs, captures, `summary.log` and the `launch_callback` entry in `next-messages.json`.

## Status services and the application controller

The `--sb-controller` workload extends the composition test with 17 pinned ranges from the private 24A446 cache. The [relocation model](controller_model.py) checks the source bytes, class sizes, selectors and SpringBoard ivar offsets. The build checks the linked instruction bindings before QEMU starts. The guest verifies the mapped ranges and calls the relocated code with [local service objects](libkernel/libs/controller_lab.h).

### Launch path

SpringBoard’s `applicationDidFinishLaunching:` runs through word 97 with logging disabled. Its pre-controller SystemStatus helper takes the feature-disabled branch and reaches its original return. The guest checks the four transformer registrations in order (domains 6, 7, 1 and 15), runs the captured monitor handler during activation and verifies both updates to the media resolver. It checks that the telephony provider stored at offset 1744 reaches the restriction controller and the application controller lands at offset 2360.

The `SBApplicationController` initializer runs through word 186. Its restriction and process-monitor paths stop before words 32 and 36 respectively. The monitor configuration selects event mask 2, an application process predicate and service class 33. The library receives both class choices and the concurrent-loading flag. The guest invokes the filters synchronously during configuration in a regular user session with unmanaged records. No asynchronous loading or live system service is involved.

| Guest record | Installed filter | Placeholder filter | Bundle lookup |
| --- | --- | --- | --- |
| SpringBoard | Accept | Accept | Found |
| Visible test application | Accept | Accept | Found |
| Restricted application | Reject | Reject | Absent |
| Restricted with always-available exception | Accept | Accept | Found |

After the launch prefix returns, the harness calls the relocated bundle lookup and entity resolution methods. The lock adapter checks acquisition and release around dictionary access in one thread. Each location and media session resolves a known identifier through a local provider, retrieves it again from its own cache and gets no result for an unknown identifier. The lookup records, cache storage, key conversion and provider responses are guest fixtures.

The controller stops immediately before `FBDisplayManager mainConfiguration` and the SplashBoard launch provider. The outer launch callback stops before the scene-hosting service. Selected prefixes return through local epilogues. The panel still shows the composition test artwork. This run does not start the full SpringBoard process, enumerate a real installation or render the home screen.

### Paired controller results

Two builds each booted the four pairs below. Each boot runs three clients with four launch passes per client. The kernel and RAM disk match within each pair.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 boots the 48 clients completed 192 launch passes, 768 domain registrations, 384 resolution sessions, 1,152 resolution calls, 1,536 filter evaluations and 768 locked lookups. Each build rejected 29 altered source ranges, 12 altered metadata fields and 4,428 altered transcripts. The two builds produced identical guest result lines, catalogs and boot summaries. The captured panels matched the previous SplashBoard workload for each profile.

### Running the controller workload

From the fork root with the [private 24A446 inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-controller
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-controller
```

The paired runner includes this workload in `--startup`. Look under `storage-lab/pac-kernel/apple-sb-controller` for the boot logs, captures, `summary.log` and the `launch_callback` entry in `next-messages.json`.

## Scene orientation, keyboard startup and layer composition

The `--sb-composition` workload uses the paired ARM64 and ARM64e profiles with the same private iOS 27.0.1 (24A446) cache as the workspace test. It adds 18 pinned instruction ranges. The [relocation model](composition_model.py) checks their selectors, class references, offsets and digests. The [guest adapters](libkernel/libs/composition_lab.h) provide the service objects and settings.

### UIKit and SpringBoard

UIKit setup reaches word 372. The guest supplies local process and user activity endpoints. `UIKeyboardSceneDelegate automaticKeyboardArbiterClient` takes four paths through the keyboard capability checks. The two automatic cases share one locally initialized client. The other two use the remote-keyboard branch with a local object. This checks initialization and routing without opening a keyboard or contacting a keyboard service.

On the explicit delegate name path, UIKit resolves SpringBoard, follows the application subclass branch and calls `setDelegate:`. The relocated setter stores the delegate at offset 16. The getter must return the same application. The rest of the setter’s capability discovery is outside this test. The guest then invokes the start of SpringBoard’s `applicationDidFinishLaunching:`. This executes its trace and enters `_startSystemStatusServerPreApplicationController`, which installs three local objects. The first unexecuted words are 27 in the callback and 40 in the helper.

The window scene initializer now reaches word 116. The original code chooses a metrics calculator at offset 456 and associates the scene. `_interfaceOrientation` selects the client or server settings. The guest supplies the orientation value, checks the null case and sizes the window accordingly.

| Pass | Keyboard branch | Calculator | Orientation | Logical window |
| --- | --- | --- | --- | --- |
| 1 | Out-of-process input | Screen, mode 100 | Upside-down portrait | 1125 × 2436 |
| 2 | Remote | Screen, device events enabled | Landscape, value 3 | 2436 × 1125 |
| 3 | Automatic, keyboard process | Scene | Landscape, value 4 | 2436 × 1125 |
| 4 | Remote | Scene | Portrait | 1125 × 2436 |

### Layer rendering

Each accepted event drives one transaction. The guest runs selected QuartzCore instructions from transaction begin and commit, `CALayer addSublayer:`, and the bounds, position, opacity and hidden setters. Single-thread transaction storage replaces the system thread-local slot. Property writes, insertion, locking and flush endpoints are local. The [guest compositor](libkernel/libs/layer_display.h) blends three layers over the original window. It checks clipping, the translucent backdrop, foreground glyphs and an indicator whose visibility changes on the second event.

Only the last portrait pass of the fresh client submits both frames to XNU. The rest run offscreen checks. Each capture is a readback of the final emulated panel with row padding removed. The layer graphic is original test artwork. A live rotation, interactive keyboard, complete launch callback, Apple's render server, GPU acceleration and the home screen remain outside this workload.

### Paired composition results

Each row covers two independently packaged builds. Every boot launches three clients and each client tests all four restore cases. The kernel and RAM disk match within each profile pair.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

The two builds cover 16 boots, 48 clients, 192 launch and scene passes, 384 transaction commits, 32 IOSurface swaps and 16 final panel readbacks. The host checks the indicator, label and background sample colors before comparing the entire RGB frame against the reviewed digest for that profile. The physical phones are outside this test.

### Running the composition workload

From the fork root, with the [private 24A446 inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-composition
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-composition
```

The workload is included in `--startup`. Its logs, panel captures and generated catalogs stay under `storage-lab/pac-kernel/apple-sb-composition`.

## FrontBoard workspace and window rendering

The `--sb-workspace` workload takes the UIKit setup path through word 309 of iOS 27.0.1 (24A446). It also exercises selected scene and window methods and renders an original test window on the emulated panel. The landscape and lettering come from the [guest software renderer](libkernel/libs/window_paint.h). They demonstrate output from XNU. SpringBoard’s home screen, Core Animation composition, touch input and hardware graphics acceleration remain untested.

### What executes

The [workspace model](workspace_model.py) checks 25 code ranges against the local cache and relocates the selected instructions into the interpreter. The guest rechecks those bytes at launch. The [guest adapters](libkernel/libs/workspace_lab.h) supply the service objects, call targets and memory for each pass.

| Stage | Apple code exercised | Guest responsibilities |
| --- | --- | --- |
| Workspace | Create options with the application delegate, set the callout queue, enter `_FBSWorkspaceInitialize` at setup word 280 and run the prefix of `_initWithCoupler:options:` through word 78 | Local coupler, lock state, queue identities, scene dictionary and workspace startup. No system FrontBoard daemon runs. |
| Scene | Create a scene identity, set definition properties, check validity, enter `UIWindowScene initWithSession:connectionOptions:` through the context binder store at word 77 | The harness requests a scene, supplies the session, settings and binder and tests missing identity and incomplete definition cases. |
| Window | `UIWindow initWithWindowScene:`, `makeKeyAndVisible` and its main queue path | Supply coordinate space, frame setup and key window state. Showing the window twice must produce only one key transition. |
| Presentation | The existing application event path accepts two timers and filters one user event | Queue two frames for the key window and drain them outside the callback. The second frame lights the right indicator. |

Each boot launches two overlapping clients offscreen. Only the fresh third client receives display ownership from the supervisor. On its fourth pass it submits two swaps through [the guest IOKit transport](libkernel/libs/window_display.c). The guest uses the local hakios MIG definitions, `IOCoreSurfaceRoot` and `IOMobileFramebuffer` with a 1125 × 2436 BGRA surface. Earlier tests that allowed overlapping clients to use the panel stalled on Bolt with the `max` CPU. This workload tests a single display owner and leaves that concurrency issue open.

The capture loader rounds the framebuffer allocation to XNU’s 16 KiB pages and aligns its start inside the EFI allocation. EFI itself hands out 4 KiB pages. With the earlier unaligned Bolt `max` address, the final 12 KiB did not match the reference. The same guest payload with aligned pages matched the reference across the entire panel.

[Panel capture](panel_capture.py) reads the emulated framebuffer through a temporary local QMP socket, strips row padding and encodes the RGB pixels. The host checks the two full-surface layer records, owner ordering, panel dimensions and final scanline digest. The output reflects the driver's scaling to each panel, including its change in aspect ratio. Only the final frame is captured.

The next contiguous UIKit setup call is word 310. Subsequent calls include keyboard scene arbitration and scene user activity setup. The separate scene probe stops before the orientation path at word 78.

### Paired workspace results

Each row covers two independently packaged builds. Every boot launches three clients and each client tests all four restore cases. The kernel and RAM disk match within each profile pair.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across two builds, the 16 boots cover 48 clients, 192 scene and window lifecycles, 32 full-surface swaps and 16 final panel captures. The host compares the final pixels separately for Bolt (1440 × 2560, 5760 bytes per row) and Apollo (1080 × 2400, 4352 bytes per row). These are QEMU virt profiles. Physical devices were outside this test.

### Running the workspace workload

From the fork root, with the [private 24A446 inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-workspace
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-workspace
```

The workload is included in `--startup`. Its logs, panel captures and generated catalogs stay under `storage-lab/pac-kernel/apple-sb-workspace`.

## SpringBoard singleton and event loop

The `--sb-events` workload runs selected iOS 27.0.1 (24A446) instructions from GraphicsServices, UIKitCore and SpringBoard on both XNU profiles. The [relocation model](event_model.py) checks 17 additional code ranges and derives the class hierarchy, ivar offsets, service selectors and shared application slot from the local cache.

### Application startup

The original setup helper runs through word 258 on its ordinary system application path. The relocated `GSEventRegisterEventCallBack` stores the callback, and the captured workloop configuration block requests QoS 33. The guest provides a local event fetcher, configuration records and a default mode stack. The original `GSEventPushRunLoopMode` operates on that stack through guest array adapters.

At word 251, `_UIApplicationInstantiateSingleton` checks its empty slot, stores the newly allocated object before calling `init`, and checks the returned identity. The guest supplies a zeroed, typed 2,384-byte allocation with the resolved SpringBoard class. The original SpringBoard initializer runs with a guest superclass initializer, orientation value and service records. The orientation manager, two weak tables, hearing coordinator, startup orientation and sync request are checked at their original offsets. No external sync takes place.

The constructor has assertion paths for duplicate construction and a different object returned by `init`. They trap in this workload. Repeated reads use the original `+[UIApplication sharedApplication]` getter. Each pass checks an empty slot on entry, the same live object before and after the loop, and an empty slot after release. This dedicated path leaves generic Objective-C allocation eligibility unchanged.

### Event delivery

The harness returns early from setup after attaching the event fetcher. This skips workspace startup and allows the original `UIApplicationMain` call at word 83 to enter `-[UIApplication _run]`. Guest adapters check accessibility startup and eleven observer requests. Four passes vary the multiwindow and lock screen flags. Scene delivery remains local.

The original `GSEventRun` mode lookup and loop back edge call a guest implementation of `CFRunLoopRunInMode`. [XNU kqueue sources](libkernel/libs/runloop.h) deliver two one-shot timers and one user signal in between. A separate cancelled timer must stay silent. The mode adapter constructs synthetic event records and invokes the registered callback on the main thread. The relocated callback reads the timestamp and routing bit, checks interaction filtering, calls the guest frame adapters and closes its autorelease pool.

| Source | Guest interaction state | Expected result |
| --- | --- | --- |
| First timer | Enabled | Reach the guest `sendEvent:` handler |
| User signal | Ignoring interactions | Skip `sendEvent:` and close the frame |
| Second timer | Enabled again | Reach `sendEvent:` and stop |

The harness changes the loop exit condition to return after three deliveries, unregisters the callback, closes the queue and releases the application. [Guest endpoints](libkernel/libs/event_lab.h) verify every step. This proves local delivery and filtering. Physical input, UIKit window dispatch, rendering and a persistent home screen remain outside this test.

Setup word 265 is the next unexecuted trace call. The following workspace path builds `FBSWorkspaceInitializationOptions` and calls `_FBSWorkspaceInitialize` at word 280. The subsequent `--sb-workspace` workload runs that path.

### Paired event results

Each row covers two independently packaged builds. Every boot launches three clients and each client tests all four restore cases. The kernel and RAM disk match within each profile pair.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 boots, 48 clients completed 192 launches, 384 live singleton reads and 576 registered callbacks. Of these, 384 reached the guest send handler and 192 were filtered. Every callback closed its frame. Both builds matched on interpreter binaries, RAM disks, per-profile EFI images and runtime records. The host rejected 17 altered source ranges and 14 changes to application or loop metadata.

### Running the event workload

From the fork root, with the [private 24A446 inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-events
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-events
```

The workload is included in `--startup`. Its logs and generated catalogs stay under `storage-lab/pac-kernel/apple-sb-events`.

## UIKit principal class lookup

The paired `--sb-uikit` workload follows the relocated launcher and `_SBSystemAppMain` into UIKitCore’s `UIApplicationMain` at word 1321 of the iOS 27.0.1 (24A446) SpringBoard entry. Both restore branches reach this call. The original argument loads pass the same `SpringBoard` literal for the principal and delegate. The test checks the principal class and returns before application creation.

### What runs

* At word 1283 the existing guest frame check drains the startup autorelease pool and returns to the original caller. The guard comparison and register restores run on the way out.
* The guest supplies `FBSystemShellInitialize`. The relocated FrontBoard options initializer, SpringBoard configuration block, setters and getters check the dark boot reset request, both values of the reduced idle timer feature, the watchdog port name and the additional registration block. The interval is one second with the feature enabled and three seconds otherwise. The watchdog name and block are cleared after use.
* The original registration block calls SpringBoard’s `initializeSystemServicesBeforeApplicationDidFinishLaunching`. Its service calls are checked in order against guest records for the application server, keybag, biometrics, idle timer, software update, application state, application support and Control Center. No system daemon is started.
* The relocated UIKit entry runs the ordinary launch path with prewarming unset or set to zero. Its setup helper uses a guest once callback and requests three configuration preloads for the application, display and device. The adapters count requests. They do not load display or device configuration. Guest calls stand in for ImageIO, BackBoard display startup and `UIApplicationInitialize`. The SDK value comes from the checked iOS 27.0 launcher version.
* At setup word 141 the guest `NSClassFromString` adapter looks up the supplied name in the cache-backed class registry. The guest Objective-C dispatcher follows `superclass` through `SpringBoard → UISystemShellApplication → UIApplication → UIResponder → NSObject → nil`. The test checks the returned class, name references, nested pool and trace order on every pass.

The [relocation model](uikit_model.py) pins 16 source ranges and checks selectors, exports, class references and literals. The [guest code](libkernel/libs/uikit_lab.h) supplies the service and UIKit boundaries. The setup path stops after word 174 and unwinds using a harness epilogue. Unsupported branches for active prewarming, extra arguments, bundle fallback and missing classes trap. This workload has no event delivery, app singleton, delegate instance, window or rendered UI.

### UIKit lookup stopping point

The first outstanding call is GraphicsServices `_GSEventRegisterEventCallBack` at setup word 179. The report also checks later call targets for event initialization, run loop mode, `_UIApplicationInstantiateSingleton` at 251 and `_FBSWorkspaceInitialize` at 280. These are static call sites. The two event initialization paths are alternatives. The `_run` send in UIKit is still outside the experiment.

### Paired UIKit results

Each row covers two independently packaged builds. Every boot launches three clients and each client tests all four restore cases. The kernel and RAM disk match within each profile pair.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 boots, 48 clients completed 192 class lookups and issued 576 preload requests. Each client checked that the initialization callback ran once and all four nested pools drained. The host rejected 11,394 modified instruction words, 16 altered source ranges, five altered event registration words and 3,924 modified transcripts. The two builds matched on the interpreter, RAM disk, per-profile EFI image and runtime records.

### Running the UIKit workload

From the fork root, with the [private 24A446 inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-uikit
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-uikit
```

The workload is included in `--startup`. Its logs and generated catalogs stay under `storage-lab/pac-kernel/apple-sb-uikit`.

## Chrono, session cache and Backlight

The paired `--sb-chrono` workload follows the iOS 27.0.1 (24A446) startup path through `+[BLSHService earlyInitialization]` at word 1281. Both the matching and mismatching restore branches reach the same code. The checkpoint records eight release arguments in order, checks them against the frame, and lets the existing path and build checks release those objects. The harness drains its own pool. Original code beyond the checkpoint has only been inspected.

The [relocation model](chrono_model.py) checks 25 additional source ranges, derives the predicate ivar offsets and verifies class, selector, dispatch and lock references. The [guest adapters](libkernel/libs/chrono_lab.h) supply process-local objects, extension records, a connection and an interaction sink. No Apple service daemon is running.

### Observer and widget results

The observer singleton initializes once per client. The relocated widget and control predicates feed the original options initializer, which enables intents and leaves live activities unset. The provider and interaction service share a guest connection. Two logical queues use serialized delivery through the guest main lane. Warmup copies a stack block and runs it after initialization returns. The original `containers` routine asks the guest set adapter to deduplicate three fixture entries into two containers.

Each client then sends six notifications through the relocated `applicationProcessStateDidChange:` method. Its callback runs the original foreground checks and the extension filter. Synchronous enumeration uses the original by-reference flag and stop byte. These are controlled notifications, independent of any phone's application lifecycle.

| Fixture | Expected observation |
| --- | --- |
| Foreground to background | Skip application lookup |
| Already foreground | Skip application lookup |
| Foreground with an unrelated extension | Filter rejects the extension |
| Foreground with an existing widget | Stop on widget descriptors |
| Foreground with an existing control | Stop on control descriptors |
| Foreground with a WidgetKit extension and neither descriptor | Send one interaction with the fixture bundle |

### Cache and Backlight results

The session singleton uses the inherited mapped image cache initializer and purge methods. Its two stores, captured callback and RAM directory are independent of the persistent cache. Every pass checks the empty directory and creates a new marker to verify write access. A matching restore preserves the persistent marker while the session cache still clears.

The Backlight entry calls the original `BLSRuntime` host setter. The original getter reads the byte under the same guest unfair lock. Each pass starts with the byte reset, verifies a clear value before startup and a set value afterward, and checks lock release. This covers host registration only. It does not start the platform service or change display brightness.

### Chrono-only stopping point

The next original call at 1283 resolves to `_objc_autoreleasePoolPop`. The following configuration block includes dark-boot state, the sleep interval and watchdog registration. The source check resolves word 1321 to UIKitCore’s `_UIApplicationMain` and verifies that the principal and delegate arguments both use `SpringBoard`. These calls are marked unexecuted in `next-messages.json`. The separate UIKit workload above extends this checkpoint.

### Paired Chrono results

Each row covers two independently packaged builds. Every boot launches three clients and each client tests all four restore cases. The kernel and RAM disk match within each profile pair.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 boots, 48 clients processed 288 notifications and recorded exactly 48 interactions. All 192 startup cases verified the session purge and host flag. The two builds matched on interpreter binaries, RAM disks, per-profile EFI images and runtime records.

### Running the Chrono workload

From the fork root, with the [private 24A446 inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-chrono
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-chrono
```

The workload is included in `--startup`. Its logs and generated catalogs stay under `storage-lab/pac-kernel/apple-sb-chrono`.

## Snapshot cleanup and restore writes

The paired `--sb-snapshots` workload follows the 24A446 `_SBSystemAppMain` branches through word 1253. A matching boot takes the shortcut at 280. Word 1254 starts a common release sequence. The next new service at 1268 is `+[SBChronoApplicationProcessStateObserver sharedInstance]`. That call, the session image cache and the UI remain outside this test.

| Input | System snapshots | Legacy flag | Preferences and restore file |
| --- | --- | --- | --- |
| First boot with no build or identifier | Keep | Off | Create |
| Matching identifier and build | Keep | Off | Unchanged |
| Changed identifier, build 12Z99 | Delete | On | Replace |
| Malformed identifier, build 24A446b | Delete | Off | Replace |

The [relocation model](snapshot_model.py) pins six ranges from the shared cache and checks the original selectors, class references, preference names and register assignments. The guest checks these ranges again before calling the relocated code. The code span includes branches, skipped instructions and traps for unsupported error paths. Each case executes only the instructions on its path.

Both prior-build mismatch cases use the build parser to compare against `13A297` and `17A370`. The earlier fixture uses 12Z99 here so both legacy decisions are taken. The original controller setters write separate bytes. The snapshot deletion routine uses a guest path and quiet logging, then calls the file manager to remove a seeded directory. A sibling marker must survive.

The relocated software defaults getter creates one provider at offset 280. Apple's alert routine clears the seven-day, three-day and tomorrow flags. The migration method removes old preferences and a domain, transfers a widget setting when present, enumerates orientation keys and resets a UIKit picker preference. A similar key must survive. The [adapters](libkernel/libs/snapshot_lab.h) supply process-local defaults suites, reference tracking and a deterministic UUID source.

The guest reads the original identifier from read-only APFS. Writes target only the corresponding file under a disposable guest RAM mount. The harness checks temporary file creation, UTF-8 write, a modeled backup exclusion, removal, rename, close and independent readback. It checks both defaults through the existing getters. No backup service runs. A write failure traps instead of entering Apple's recovery path. Changes disappear on unmount or process exit.

### Next startup dependency

Static inspection of the observer initializer found the visible predicates for widgets and controls, a widget extension provider, an interaction event service and two Chrono queue labels. The queued block requests the provider’s `containers`. The snapshots workload stops before observer initialization. The Chrono workload above exercises this path.

### Paired snapshot results

Each row covers two independently packaged builds. Every boot launches three clients and each client tests all four restore cases. The kernel and RAM disk match within each profile pair.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 boots, 48 clients completed 192 cases. They purged 96 snapshot directories, reset 432 warning flags and transferred 96 widget settings. All 144 new identifiers matched on readback. The other 48 cases preserved the matching identifier and skipped the migration. Both packages produced identical interpreter binaries, RAM disks, reports and runtime records.

### Running the snapshots workload

From the fork root, with the [private 24A446 inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-snapshots
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-snapshots
```

The workload is included in `--startup`. Its logs and generated catalogs stay under `storage-lab/pac-kernel/apple-sb-snapshots`.

## Login sessions and wallpaper migration

The paired `--sb-wallpaper` workload extends the 24A446 `_SBSystemAppMain` prefix through word 1006. It stops before the snapshot decision at word 1007. A matching identifier and build still take the earlier shortcut. The length describes the span of code examined. Each case follows its own branches.

| Guest inputs | Wallpaper cache | Legacy wallpaper migration |
| --- | --- | --- |
| No prior build or identifier, default single-user mode | Clear | No recognized names, leave the existing destination alone |
| Matching identifier and build, single user | Skip | Leave all six files in place |
| Changed identifier, older build, signed-in multi-user session | Skip | Move six files, replace five stale destinations |
| Malformed identifier, newer build, multi-user login screen | Clear | Move two files and observe four missing sources |

The [relocation model](wallpaper_model.py) checks seven additional code ranges, the class and selector references and all six original filename literals. The guest checks the pinned bytes again. It calls the existing `UMUserManager` singleton and multi-user paths. The relocated `isLoginSession` forwarding method receives a controlled session answer. No real user records or device keybag are consulted.

The original `PBUIWallpaperCache` getter takes its once path on the first case. A non-ephemeral profile fixture selects the current container at initialization. The [guest adapters](libkernel/libs/wallpaper_lab.h) supply the cache object, image store, options, group accounting and serial queue delivery. The relocated `removeEverythingWithCompletion:` creates three blocks. The test copies their captures, drains image and directory work after return and requires both group leaves before invoking the nil-completion notification. It checks the memory contents and the empty, writable replacement directory. Skipped cases must retain their seeded data.

The file loop uses a separate Library under the per-case guest RAM mount. It performs a Foundation search, checks the existing SpringBoard directory, enumerates real directory entries and tests the six names for exact membership. Once any source matches, SpringBoard issues a destination removal and a move for **every** name. In the partial case a stale destination with a missing source disappears. The adapter checks XNU unlink and rename results, unique bytes at each path, unrelated files and a near match. All fixtures are disposable. No real wallpapers or host preferences participate.

The relocated `PTDefaults` singleton writes four modeled flags. The archive reset occurs only on the older build, using the existing build comparator. The next snapshot and update-defaults calls are recorded as unexecuted in `next-messages.json`. Rendering, real session services and persistent preferences remain outside the test.

### Paired wallpaper results

Each row covers two independently packaged builds. Every boot launches three clients and each client tests all four restore cases. The kernel and RAM disk match within each profile pair.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 boots the 48 clients ran 192 cases. They completed 96 wallpaper cache resets and 384 file moves. All 192 missing-source attempts returned the expected error. The interpreters, RAM disks, catalogs, boot summaries and runtime records matched across the two builds.

### Running the wallpaper workload

From the fork root, with the [private 24A446 inputs](../../../../paired-qemu.md) available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-wallpaper
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-wallpaper
```

The workload is included in `--startup`. Its logs and generated catalogs stay under `storage-lab/pac-kernel/apple-sb-wallpaper`.

## Container migration and persistent image cleanup

The paired `--sb-migration` test extends the restore workload through word 800 of iOS 27.0.1 build 24A446’s `_SBSystemAppMain`. This is a prefix of 801 words with conditional branches. A matching boot skips all cleanup. Each of the other three cases runs the inherited image cleanup method. Only the older build takes the two-container migration branch.

| Guest scenario | Legacy directory sweep | Persistent cache |
| --- | --- | --- |
| No restore identifier or prior build | Skip | Create singleton, clear |
| Same identifier and build | Skip | Keep memory and disk contents |
| Changed identifier, prior build `13Z99` | Sweep current and system containers | Reuse singleton, clear |
| Malformed identifier, prior build `24A446b` | Skip | Reuse singleton, clear |

### Code and filesystem boundaries

* [The relocation model](migration_model.py) checks 13 original source ranges, selector targets, class names, inheritance, object sizes and block layouts. The guest verifies the bytes of each pinned range from the read-only shared cache. The two build modes use the same control flow with pointer authentication instructions retained on ARM64e. Debug logging is disabled and unsupported exception paths trap.
* The original `BSPathProviderFactory` methods select the current and system providers. The relocated `cachesPath` implementations use a Foundation search and an appended `Caches` component respectively. [Guest adapters](libkernel/libs/migration_lab.h) supply the system Library URL, URL operations and directory attributes. The system fixture is nested below the disposable current cache mount, so the top-level enumeration must respect the skip-descendants option.
* The original migration loop visits 18 current entries in two batches and three system entries in one batch. The file adapter uses XNU directory reads and directory-only opens. In each container, only the directory `old.sharedimagecache` and its marker may be removed. The regular file `file.sharedimagecache` and the directory `old.SharedImageCache` must survive with their contents intact. The test checks both target directories remain intact outside the older-build case.
* `+[SBFMappedImageCache systemAppPersistenteCache]` runs the once path. The inherited `initWithUniqueIdentifier:` asks the factory for a current provider and the options method stores it. The project supplies the final options-based initializer, two seeded memory stores and a synthetic `Persistent` directory. The getter is reused across the four scenarios within one client.
* The inherited `-[BSUIMappedImageCache removeAllImagesWithCompletion:]` builds a stack block with a nil completion. The adapter copies the invoke pointer and retains the cache for deferred delivery through the guest main lane. The test verifies the old file still exists before draining the queue. The original callback sends both memory clears and the directory remove and create messages. The file manager bridge limits deletion to the known fixtures. XNU must report an empty directory after recreation and a fresh file must round-trip there.
* This tests the targeted startup sequence. It does not implement a general container service, arbitrary directory deletion, full mapped image storage or the production cache queue. `next-messages.json` marks the next user and wallpaper checks at word 801 onward as unexecuted. Saving the new build and restore identifier and displaying the UI remain pending.

### Running the migration test

Use the same [private inputs](../../../../paired-qemu.md) as the restore workload. From the fork root run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-migration
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-migration
```

The paired runner also includes this workload in `--startup`. Its manifests and logs are local under `storage-lab/pac-kernel/apple-sb-migration`.

### Paired migration results

Each row includes two builds with three client launches per boot and four startup scenarios per launch. The kernel and RAM disk were identical within each pair.

| Mode | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 boots, 48 clients ran 192 cases, removed 96 legacy directories, cleared 288 memory stores and recreated the persistent directory 144 times. All 48 matching cases kept the seeded contents. The interpreter binaries, RAM disks, catalogs and guest runtime records matched across builds. Host controls rejected 13 modified migration ranges, 6,428 mutated words across the startup sequence and 3,516 altered transcripts per build.

The interpreter string tables reached 32,808 bytes on ARM64 and 33,152 on ARM64e. The guest framework audit now keeps at most 64 KiB of strings and 2,048 names, with a separate bound on the symbol records.

## File manager and restore cache cleanup

The paired `--sb-restore` workload continues past the identifier comparison. A matching identifier and build skip the sweep at word 280. The other cases run word 281 through the build threshold decision at word 430 of `_SBSystemAppMain`. The checkpoint observes each branch before continuing to the test's own cleanup.

* [The host model](restore_model.py) verifies seven source ranges in the private 24A446 cache, including the original five prefixes, the directory search arguments and the build cutoff. Each guest checks the same source bytes. The relocated `+[NSFileManager defaultManager]` uses its once block and `-init` to construct a single 32-byte manager. The original code installs its bridge at offset 24. ARM64e uses a signed stack block, while baseline calls the same callback with a borrowed capture.
* [The guest adapters](libkernel/libs/restore_lab.h) provide allocation, a local file manager bridge, collections and reference tracking. Foundation's directory and removal wrappers forward to this bridge. The original SpringBoard loops enumerate both collections and choose which paths to remove. The guest reads directory entries through XNU, returns batches of 16 and 2, and checks 18 names against all five prefixes. A separate exact-name check limits unlink operations to the five disposable targets.
* Each case first checks the files on the read-only APFS RAM root. It mounts a fresh writable `ramfs` over the synthetic user's `Library/Caches` directory and creates the same fixtures there with exclusive creation. After the decision it checks the contents of every survivor, verifies the missing names, unmounts the directory and verifies that the APFS originals are still present. No host or phone caches participate.

| Case | Expected cache result | Build check |
| --- | --- | --- |
| Missing identifier and saved build | Remove 5, preserve 13 | Message to nil returns zero |
| Matching identifier and build | Leave 18 intact | Skip the manager and comparison |
| Different identifier, saved build `13Z99` | Remove 5, preserve 13 | Earlier than `14A9999` |
| Malformed identifier, saved build `24A446b` | Remove 5, preserve 13 | Later than `14A9999` |

The older build replaces `23Z99` only in this workload. The comparison uses the relocated `compareBuildVersionString:withPrecision:`, initializer and comparator. Near misses include changed case and a prefix occurring after the first character.

### Paired results

Each row counts four startup cases per client and three clients per boot. Both profiles used the same kernel and RAM disk within each pair. Results include the independent rebuild.

| Build | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across both builds, 48 clients ran 192 startup cases. The manager was initialized 48 times and handled 144 scans. Those scans checked 2,592 entries and removed 720 matching fixtures. The other 1,872 files survived. The 48 skipped scans left another 864 files untouched.

The independent rebuild matched the interpreters, RAM disks, catalogs and runtime records. Each build rejected seven altered file manager code ranges, 5,086 changed instruction words across the startup path and 3,420 altered transcripts.

Run from the fork root with the same [private inputs](../../../../paired-qemu.md) as the path test.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-restore
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-restore
```

The paired runner includes this workload in `--startup`. Private results stay under `storage-lab/pac-kernel/apple-sb-restore`. The report records both unexecuted branches in `next-messages.json`. The legacy branch at word 442 leads to `BSPathProviderFactory`. The other branch at word 431 leads toward `SBFMappedImageCache`. Later snapshot work, saving the new build and replacing the restore identifier are outside this test. It does not launch the SpringBoard UI.

## Foundation paths and the restore identifier

The paired `--sb-path` workload continues at word 196 of `_SBSystemAppMain` and tests the restore decision through word 280. It uses real files in the guest APFS RAM disk. All identifiers and user roots are synthetic. Neither the Mac's preferences nor either phone's data is used.

### What runs

* [The host model](path_model.py) validates eight source ranges and the original two-element path suffix from the private 24A446 cache. The relocated Foundation search wrapper receives `NSSearchPathForDirectoriesInDomains(5,1,1)`. A local provider returns the test user's Library path. The initialization runs once per process.
* The guest executes the relocated `NSArray firstObject`, `NSString pathComponents` and `+pathWithComponents:` forwarding code. [Project adapters](libkernel/libs/path_lab.c) handle the arrays, short ASCII components, UTF-16 character copy, splitting and final join. They reject traversal components, separators inside a component and truncation. The test bounds the input before the original dynamic stack allocation. The long-path, URL and alternate array-copy branches are outside this workload.
* The original `+stringWithContentsOfFile:encoding:error:` and `-initWithContentsOfFile:encoding:error:` control flow uses a project byte reader. It opens the assembled path read-only through guest XNU, reads through EOF and closes the descriptor. The decoder accepts NUL-free UTF-8 shorter than 96 bytes. It preserves the newline and non-ASCII bytes. On decoding failure the relocated initializer owns the receiver release.
* The startup code checks the error domain, distinguishes file-not-found from decoding failure and requests different log levels. Local adapters supply the error objects and observe the log checks with output disabled. The test checks the path, error output, retained error and comparison flag in the startup frame. It saves the file result from x21 at the checkpoint. When the identifiers match, the relocated `SBFBuildVersion isEqual:` checks both builds.

### Cases in every client

Every path below ends in `/Library/SpringBoard/SBLastRestoreIdentifier`. The missing case includes a sibling file so the parent directory exists. The matching case supplies a saved identifier in addition to the saved build from the preceding version test.

| Guest home | File content | Expected result |
| --- | --- | --- |
| `/var/new` | Absent | Cocoa 260, debug log check |
| `/var/mobile` | `lab-restore` | Identifier and build match |
| `/var/other` | `lab-restore-é` followed by LF | Exact text retained, identifier differs |
| `/var/invalid` | `lab-` followed by bytes C0 AF | Cocoa 261, error log check |

The guest log counts four open attempts, three successful opens and closes, and two decoded strings. A separate 7-Zip check enumerates the files and extracts each fixture directly from both APFS images for byte comparison.

### Paired results

Each row counts four startup cases per client and three clients per boot. Both profiles used the same kernel and RAM disk within each pair. Results include the independent rebuild.

| Build | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 boots, 48 clients exercised 192 restore decisions. Each case ran 48 times across the two builds. Both builds matched on guest runtime records, interpreters and RAM disks. Per build the host checks rejected eight altered path code ranges, 4,466 modified instruction words across the cumulative startup path and 3,348 altered transcripts.

From the fork root with the [private inputs](../../../../paired-qemu.md) and 7-Zip installed, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-path
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-path
```

The paired runner includes this workload in `--startup`. Private results stay under `storage-lab/pac-kernel/apple-sb-path`. The harness stops at the decision. The matching branch originally jumps to cleanup at word 1254. On mismatch SpringBoard continues at word 281 and reaches `NSFileManager defaultManager` at 293. Both targets in `next-messages.json` are static continuations. The test performs its own cleanup and never changes preferences or renders the SpringBoard UI.

## Boot defaults and system version

The paired `--sb-version` workload continues from word 152 through 195 of `_SBSystemAppMain`. It reaches the saved restore identifier and stops before the following path lookup. The guest checks the actual values in the startup frame at byte offsets 72 (dictionary), 104 (boot defaults), 152 (previous build), 160 (current build) and 168 (restore identifier). The harness saves the earlier Boolean and user-mode results separately before their registers are reused.

* [Version code selection and validation](version_model.py) pins eleven source ranges from the private 24A446 cache. The boot getter and allocation callback both use a signed 32-bit ivar offset load. Scaling those loads by four locates the same offset cell as the `_lazy_bootDefaults` ivar table entry. Its value is 56. The earlier value of 32 came from incorrectly scaling the load by eight.
* The relocated getter creates one 48-byte `SBBootDefaults` provider through the project runtime. The first two registrations in `_bindAndRegisterDefaults` bind `lastSystemBuildVersion` to `SBLastSystemVersion` and `lastRestoreIdentifier` to `SBLastRestoreIdentifier`. The test returns there. ARM64e uses the signed stack block, while baseline uses a borrowed capture and a function callback.
* The host extracts the original `/System/Library/CoreServices/SystemVersion.plist` from the private APFS image with 7-Zip. It verifies SHA-256 and the three expected fields using plistlib. The guest receives the original XML bytes. The relocated `_CFCopySystemVersionDictionary` and its initialization path use a [local read-only provider](libkernel/libs/version_lab.c) for those three string fields. Four copies share one cached dictionary. The guest verifies iPhone OS 27.0.1, build `24A446`.
* Both initializer sends use Apple's relocated `SBFBuildVersion initWithString:` body. Project adapters supply allocation, superclass initialization, ASCII string operations and lifetime management. The 48-byte layout has separate reference accounting. At the checkpoint the harness calls the five original getters and the precision comparator. Destruction runs the relocated cleanup routine. Each client checks all eight allocations, including the failed initializer for the absent saved build.

| Controlled previous build | Restore identifier | Current compared with previous at precision 0 / 1 / 2 |
| --- | --- | --- |
| Absent | Absent | Previous initializer returns nil, comparison skipped |
| `24A446` | Absent | Equal / equal / equal |
| `23Z99` | `lab-restore` | Greater / greater / greater |
| `24A446b` | `lab-restore` | Equal / equal / less |

The comparison is an extra check at the stopping point. The saved preferences are fixtures. This workload does not read a device's preferences, launch the SpringBoard UI, or provide general Foundation string and file support.

### Paired results

Each row counts four startup cases per client and three clients per boot. Both profiles used the same kernel and RAM disk within each pair. Results include the independent rebuild.

| Build | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 boots, 48 clients ran 192 startup cases and 432 comparisons. Each build rejected 11 altered code ranges, 3 changed plist inputs, 3,692 altered instruction words and 3,276 modified transcripts. The independent builds matched on interpreter, RAM disk, runtime records and catalogs.

Run from the fork root with the [private inputs](../../../../paired-qemu.md), 7-Zip (`7zz`) and the raw APFS image at `$lab/ios-inputs/24A446/images/system.dmg`.

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-version
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-version
```

The paired runner includes this workload in `--startup`. Private results stay under `storage-lab/pac-kernel/apple-sb-version`. The static continuation in `next-messages.json` starts with `NSSearchPathForDirectoriesInDomains(5,1,1)` and appends `SpringBoard/SBLastRestoreIdentifier` before the file read. These calls have not run in this workload.

## Language notification and preferred languages

The paired `--sb-language` workload reaches instruction offset 152 of `_SBSystemAppMain`. Each pass registers for `com.apple.language.changed`, asks `NSLocale` for the preferred languages and replaces the saved list. The harness posts a matching notification inside the guest and drains the main queue. It stops at the comparison decision. There is no change to the Mac or phone language.

### What runs

* The [reader](language_model.py) checks 11 code ranges in build 24A446. It resolves the CoreFoundation and Foundation methods from the NSLocale metaclass lists, the notification name, the original callback block, the main queue and the saved language slot. The guest checks the mapped bytes before running the linked copies. ARM64e retains the frame and callback signing instructions. ARM64 substitutes ordinary returns and no-ops for the paired authentication instructions.
* The CoreFoundation getter runs the atomic initialization flag and once paths. The project provides local center storage and a process-local observer registry. The linked registration wrapper chooses the wildcard object and null-observer substitutions and passes the resulting flags to the registry. System-wide notification transport, process-fork handling and arbitrary observer options remain outside this workload.
* The [message dispatcher](libkernel/libs/cache_dispatch.c) binds `+[NSLocale preferredLanguages]` and the Foundation category method `+[NSLocale _preferredLanguages]` by owner, selector, source image and type encoding. The private method uses a project once adapter and the first six instructions of the initializer. The Swift language source and array bridge use [controlled pairs of language identifiers](libkernel/libs/language_lab.c) and owned proxy objects. These fixtures do not load user preferences or implement general Swift arrays.
* A matching post calls the relocated SpringBoard callback. The [queue adapter](libkernel/libs/language_queue.h) enqueues its work using the project's existing dispatch main lane. The guest verifies that the callback has returned before the comparison runs. Unrelated posts and posts after removal must leave the queue empty.
* Two passes outside setup skip the lock coordinator. Two passes in simulated setup reach a nil lock coordinator. The callback re-reads the list and branches on the result of a local ordered comparison. Two lists match, one changes the second language, and one reverses the order. On the changed path the original code sets its in-progress flag. Both outcomes return through a test checkpoint before system actions. The harness verifies list ownership with weak references across replacements, pool drains and teardown.

### Paired results

Each row counts startup passes over two independent builds with three clients per boot. The two profiles used the same kernel and RAM disk within each pair.

| Build | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 boots, 48 clients processed 192 matching notifications, ignored 384 posts with a different name or a removed observer and released 384 list objects. Both builds matched on interpreters, RAM disks, runtime records and catalogs. Host controls rejected 11 changed source ranges, 2,800 altered linked words including trap slots, and 3,204 altered transcripts per build.

From the fork root with the [paired inputs](../../../../paired-qemu.md), run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-language
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-language
```

The paired runner includes this workload in `--startup`. Private results stay under `storage-lab/pac-kernel/apple-sb-language`. The next main-thread sends resolve to `localDefaults` and `bootDefaults`. Separate cache inspection shows that the boot defaults getter uses a once block to allocate a 48-byte `SBBootDefaults` instance and stores it at offset 56 in the local defaults object. This test stops before those sends and does not render SpringBoard.

## SQLite configuration and AppSupport defaults

The paired `--sb-sqlite` test reaches instruction offset 133 of `_SBSystemAppMain`. The earlier single-user and multi-user paths now converge on the same three calls. The project interpreter runs linked copies of the startup paths from iOS build 24A446. No database is opened. Each client has private writable settings, and the mapped cache stays read-only.

| Startup call | State observed after the calls |
| --- | --- |
| `sqlite3_config(13, 0, 0)` | Both lookaside settings are zero, disabling the small-allocation pool |
| `CPSqliteSetDefaultPageCacheSize(10)` | The page-cache default is 10 |
| `CPSqliteSetDefaultSharedCacheModeEnabledState(1)` | Shared-cache mode is enabled in the AppSupport defaults |

The [reader](sqlite_model.py) resolves the three exports and checks the case table, error logging path, strings and initial settings. The guest verifies 13 input ranges. The linked configuration routine retains the original table and branch distances, including the relative jump to case 13. We replace unused case bodies with traps. ARM64e retains frame authentication. ARM64 uses a no-op and ordinary return in place of the paired frame instructions.

The [guest test](libkernel/libs/sqlite_lab.c) checks the initial lookaside settings of 1,200 bytes and 40 slots. Before each startup pass it sets a distinct pair of nonzero values, sets a larger page cache and disables sharing. This catches dropped stores and swapped variadic arguments. A page-cache request below 10 must leave the previous value intact. An unknown configuration request must return `SQLITE_ERROR`. With the private initialization flag set, a late request must return `SQLITE_MISUSE` without changing either setting. A local log sink validates the diagnostic arguments. The [Mac control](sqlite_control.c) exercises the public SQLite return codes with real initialization in a separate process.

### Paired results

Each row counts startup passes across two independent builds. Each boot ran three clients with four startup passes per client. Each profile pair shared the same kernel and RAM disk.

| Build | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 QEMU boots, 48 clients verified 192 startup configurations. Both builds matched on interpreters, RAM disks, catalogs and runtime records. Host controls rejected 13 altered cache ranges, 1,886 altered words including table and trap entries, and 3,132 altered transcripts per build.

From the fork root with the [paired inputs](../../../../paired-qemu.md), run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-sqlite
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-sqlite
```

The paired runner includes this workload in `--startup`. Private results stay under `storage-lab/pac-kernel/apple-sb-sqlite`. The next calls obtain the Darwin notification center and add an observer for `com.apple.language.changed`. The host verified their bindings and the callback address. The [next workload](#language-notification-and-preferred-languages) covers local delivery.

## Launch queue and process I/O policy

The paired `--sb-io` test extends the relocated `_SBSystemAppMain` prefix from 105 to 126 instructions. Both paths reach the same checkpoint before SQLite configuration. Branches skip different parts of the prefix. This is still a client in the project interpreter. It does not launch the SpringBoard UI.

* The [cache reader](io_model.py) checks 11 code ranges from build 24A446, resolves direct calls, authenticated import stubs and two global block descriptors, and locates the original once token. The guest checks the source ranges in its read-only mappings. ARM64e keeps frame authentication. The baseline build substitutes ordinary returns and no-ops for paired frame instructions.
* The single-user cases skip the queue. Both multi-user cases ask for queue 25 with zero flags. The [queue adapter](libkernel/libs/launch_queue.h) maps only this request to the project's parallel queue. It uses compiled blocks, dispatch and fresh guest pthreads. It does not reproduce system QoS scheduling. The main thread waits for each worker to publish its Mach port before joining it at the checkpoint. The test verifies retirement, stack reclamation and queue ownership.
* The two callbacks run linked copies of the launch block entry and `_SBPrepareLaunchSentinelIfNecessary`. The first takes the slow path through dispatch once and the second observes the completed token. The inner callback runs the first four instructions with a matching return sequence. Its call to `_BYSetupAssistantPrepareLaunchSentinel` lands on a local counter. Setup Assistant itself never runs.
* Both paths use the linked libsystem_kernel wrappers for `setiopolicy_np(9, 0, 1)` and policy readback. The [syscall adapter](libkernel/libs/io_lab.c) passes the request to guest XNU. The process lacks permission to enable writes under low-space conditions. Each request returned `EPERM`. The original error path assembled an 18-byte log payload. A local sink checked the format, errno and message. Policy readbacks matched the initial value. The test neither fills a disk nor changes the system image.

### Paired results

Each row counts startup passes across two builds. Each boot ran three clients with four user-mode fixtures each. Profiles shared the same kernel and RAM disk within each pair.

| Build | Bolt CPU | Apollo CPU | Bolt passes | Apollo passes |
| --- | --- | --- | --- | --- |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 QEMU boots, 48 clients checked 192 denied policy requests, 96 worker callbacks and 48 calls to the Setup Assistant boundary. Both builds matched on interpreters, RAM disks, catalogs and runtime records. Host checks rejected 1,124 altered words and 3,084 altered transcripts per build.

From the fork root with the [paired inputs](../../../../paired-qemu.md), run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-io
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-io
```

The paired runner includes this workload in `--startup`. Private results stay under `storage-lab/pac-kernel/apple-sb-io`. The host resolves the next main-thread call to `_sqlite3_config` at instruction offset 128. The two calls after it set the default page-cache size and shared-cache mode through AppSupport. The [next workload](#sqlite-configuration-and-appsupport-defaults) runs all three calls.

## Startup signpost and user mode

The paired `--sb-users` test runs the second logging call and the first user-mode decision in `_SBSystemAppMain` from build 24A446. The relocated prefix contains 105 instructions. The original conditional branch at index 97 jumps to index 114 on the single-user path. The multi-user path runs an extra trace through index 104. Two project checkpoints record which path ran and return to the harness. The original SpringBoard process and UI have yet to launch.

The [host reader](user_model.py) checks original code hashes, method encodings, class references, call destinations, cached mode byte and dictionary strings. The guest checks the source ranges against the read-only mapping. The [runtime bindings](libkernel/libs/user_lab.c) work with the following parts of the original code.

* The signpost uses the `SB_STARTUP` name and the format string from SpringBoard. Local callbacks validate the payload, enabled and disabled paths, the ordinary trace and the additional multi-user trace. No system telemetry is sent.
* `+[UMUserManager sharedManager]` returns the same object on four passes. ARM64e runs the copied getter with a signed stack block. ARM64 uses a borrowed capture with `dispatch_once_f`. Both run the copied allocation callback and initializer. The project supplies a 40-byte class model and checks that the initializer clears the switch flag after calling its superclass. The model reserves space for its ownership counter and does not implement the user list.
* `-[UMUserManager isMultiUser]` reaches the mode getter. The workload retains the frame and device-mode portion of `+[UMMobileKeyBag initialize]`, omitting notification registration. The lab supplies a small dictionary and string operations with borrowed lifetimes. The original code compares the values and writes the cached bytes. No device account, keybag service or actual user switch is involved.
* Only the modeled mode cache is reset between fixtures. The second read in each fixture must keep the same value after changing the source, with no new dictionary lookup. The manager must survive each pool drain and its weak reference must clear on teardown.

| Supplied mode | Multi-user result | Ephemeral flag | Extra trace |
| --- | ---: | ---: | ---: |
| Missing mode key | 0 | 0 | 0 |
| Single user | 0 | 0 | 0 |
| Multi-user, regular | 1 | 0 | 1 |
| Multi-user, ephemeral | 1 | 1 | 1 |

The input spells the last constant `MKBUserTypeEphimeral`. The test checks that exact spelling. The guest interpreter now keeps its local symbol strings in a separate bounded buffer. The previous 32 KiB workspace could no longer fit both the symbol records and their names.

### Paired results for user mode

Each row uses the same guest kernel and RAM disk for both profiles. Both builds launch two concurrent clients and one fresh client per boot.

| Interpreter | Bolt CPU | Apollo CPU | Bolt decisions over two builds | Apollo decisions over two builds |
| --- | --- | --- | ---: | ---: |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

In 16 QEMU boots, 48 clients made 192 decisions and checked 192 repeated reads. Each branch ran 96 times. Both builds matched on interpreters, RAM disks, catalogs and runtime records. Host checks rejected 860 altered instruction words and 3,036 altered transcripts per build.

From the fork root with the [paired inputs](../../../../paired-qemu.md), run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-users
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-users
```

The paired runner includes this test in `--startup`. Private outputs stay under `storage-lab/pac-kernel/apple-sb-users`. On the single-user path the host resolves the next call to `_setiopolicy_np`. The multi-user path first calls `_dispatch_get_global_queue` and `_dispatch_async`. The [next workload](#launch-queue-and-process-io-policy) exercises those continuations.

## UI thread priority in guest XNU

The paired `--sb-priority` test reaches the call to `_BSSetMainThreadPriorityFixedForUI(1)` and returns to the harness before the second `_SBLogTelemetrySignposts` call. Both guest kernels reported a real change from timesharing to fixed priority. The client then called the same routine with zero and verified that timesharing resumed. These results cover the startup sequence in the project interpreter. Full SpringBoard launch and rendering remain open.

### Code and policy checks

* The [reader](priority_model.py) checks the first 63 instructions of `_SBSystemAppMain`, all 109 instructions of the BaseBoard routine, both four-instruction pthread wrappers and the first eight instructions of `proc_setthread_cpupercent` against build 24A446. It resolves the original bindings before emitting private linked copies. The guest checks the corresponding ranges in its read-only cache mapping.
* ARM64e keeps the original signed entry and authenticated return. The baseline interpreter substitutes a no-op and ordinary return for the two frame authentication instructions. The lab supplies main-thread identification from the initial pthread, diagnostic callbacks and an invalid-argument return for the CPU helper.
* The [guest adapters](libkernel/libs/priority_lab.c) check the wrapper arguments and call `bsdthread_ctl` on the calling guest thread. A separate Mach `thread_policy_get` request reads `THREAD_EXTENDED_POLICY`. The test rejects a default-only reply, an unexpected message layout or any wrong policy. Host controls check both local XNU header sets.
* The guest checks the packed CPU limit and requires success from `proc_rlimit_control` for 90 percent over 30 ms. The zero argument to the BaseBoard routine restores scheduling mode only. The CPU limit can remain until client exit. This test does not measure sustained CPU throttling.
* A real worker calls the routine once and must emit a local diagnostic without either policy request. Three injected adapter failures cover fixed priority, the CPU limit and timeshare restoration. The test checks diagnostic payloads, including the CPU error number, and reads the resulting policy. Two invalid CPU arguments must return `EINVAL` without a kernel request.

### Paired results for priority

The same kernel and RAM disk were used within each pair. Each boot launches two concurrent clients and one fresh client. Each client runs all four defaults cases, including the false override that skips the transaction request. The UI priority call runs in every case. Counts below exclude the injected failures and their cleanup.

| Interpreter | Bolt CPU | Apollo CPU | Bolt cycles over two builds | Apollo cycles over two builds |
| --- | --- | --- | ---: | ---: |
| ARM64 | Cortex-A55 | Cortex-A76 | 24/24 | 24/24 |
| ARM64 | max | max | 24/24 | 24/24 |
| ARM64e | Cortex-A710 | Cortex-A710 | 24/24 | 24/24 |
| ARM64e | max | max | 24/24 | 24/24 |

Across 16 QEMU boots, 48 clients completed 192 policy cycles. Both builds matched on the interpreters, RAM disks, catalogs and runtime records. The host rejected 558 one-word changes to linked instructions and 2,940 altered transcripts per build.

From the fork root with the [paired inputs](../../../../paired-qemu.md), run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --sb-priority
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --sb-priority
```

The paired runner includes the workload in `--startup`. The private build and logs live in `storage-lab/pac-kernel/apple-sb-priority` under the lab directory. The separate `--sb-users` workload continues from this point.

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
