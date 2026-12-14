# Instance variables and designated initializers

The paired `--ivars` workload extends the [proxy object tests](instances.md). A [compiled Objective-C client](libkernel/libs/ivar_client.m) supplies real selector sends and the 24A446 shared cache supplies field locations, method owners and type encodings. Project code implements the six selected class behaviors. The cache stays read-only. Reading a method signature cannot establish all side effects of an Apple initializer, and this test does not execute SpringBoard.

## Six initializer examples

| SpringBoard class | Initializer | Fields and checks |
| --- | --- | --- |
| `SBContinuitySessionSystemEvent` | `initWithType:` | Negative signed 64-bit `_type`, getter and consuming nil return |
| `SBSwitcherAccessoryLayoutElement` | `initWithType:` | Unsigned `_type` with the high bit set |
| `SBIdleTimerConfigurationDisablesTimerSetting` | `initWithPrecedence:` | Unsigned `_precedence` and getter |
| `SBDeviceMotionVector` | `initWithX:y:z:` | Three double arguments and separate `x`, `y`, `z` getters |
| `SBSAAbstractDictionaryBackedContextMutator` | `initWithMutatableInstance:` | Strong `_mutatable` field, reassignment and clearing |
| `SBSAAbstractDictionaryBackedPreferencesMutator` | `initWithMutatableInstance:` | Strong `_mutatable` field, last release during owner teardown |

The [adapters](libkernel/libs/ivars.c) check the winning method's class, side, list image, selector and signature. Each adapter starts initialization at the superclass and writes to the receiver only after success. Integer sends use the existing word dispatcher. The vector's selector-specific functions handle floating-point arguments and returns directly. Sending the vector operations through the word ABI is unsupported.

Four classes already supported the default construction path. The event and vector now allow allocation for their designated initializers. Their own plain `init` remains unavailable, so `new` and `objc_alloc_init` still decline them. This adds two layouts to the 1,266 previously constructible proxies. The existing `instance-index.tsv` continues to describe the default path. The new browser identifies the six named initializers.

## Field coverage

The [guest](ivar_index.h) and [Mac reader](ivar_index.py) independently walk the cache's class records, 32-byte field entries and indirect offset cells using [Apple's runtime structure definitions](https://github.com/apple-oss-distributions/objc4/blob/main/runtime/objc-runtime-new.h). Each digest includes the class key, instance start and size, field offset, alignment exponent, width, name and complete type string. The longest observed type encoding is 6,013 bytes. Both readers produced digest `12327644691375581730`.

| Classification | Declared fields |
| --- | ---: |
| Scalar layouts for checked access (`B`, `q`, `Q`, `d`) | 6,164 |
| Explicitly supported strong references | 2 |
| Bitfields | 207 |
| Missing type encoding | 31 |
| Zero-length fields | 4 |
| Other metadata | 12,118 |
| **Total across 2,309 declaring classes** | **18,526** |

Scalar access requires a live project allocation, a field descriptor from the index, a compatible declaring class, an exact type and width, and storage within the raw instance beyond the class pointer. The count describes recognized layouts. Only selected fields are exercised as writable storage. The [guest probes](libkernel/libs/ivar_lab.c) reach the inherited `_sceneIDGeneration` field on `SBFullKeyboardAccessUISceneController` at offset 24 and check that neighboring bytes stay zero. They reject a foreign field, a forged offset, a class-pointer write, a mismatched width and a signedness mismatch.

The two mutators each have one object field at offset 8, a strong layout of `01 00` and no weak layout. The test retains the new value before releasing the previous value. It checks self-assignment of the stored value, explicit clearing and automatic release at teardown using weak observers. Access assumes client-thread confinement. General weak fields, other ownership layouts, packed bitfield writes and arbitrary structure access are outside this workload.

## Verification

Each pair uses the same kernel and RAM disk. Each boot starts two concurrent clients and then a fresh third client. The table counts client launches. These are QEMU results only.

| Profile | Interpreter | CPU | First build | Repeat build |
| --- | --- | --- | ---: | ---: |
| Bolt | ARM64 | Cortex-A55 | 3/3 | 3/3 |
| Apollo | ARM64 | Cortex-A76 | 3/3 | 3/3 |
| Bolt | ARM64 | max | 3/3 | 3/3 |
| Apollo | ARM64 | max | 3/3 | 3/3 |
| Bolt | ARM64e | Cortex-A710 | 3/3 | 3/3 |
| Apollo | ARM64e | Cortex-A710 | 3/3 | 3/3 |
| Bolt | ARM64e | max | 3/3 | 3/3 |
| Apollo | ARM64e | max | 3/3 | 3/3 |

Each client checks ten additional allocations and matching frees. The allocator must be empty at shutdown. The Mac controls reject nine malformed field layouts and 2,652 altered transcripts per build. The previous instance suite also ran separately on both profiles.

## Reproduction

From the fork root with the [paired setup](../../../../paired-qemu.md) and private inputs, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --ivars
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --ivars
node "$suite/check_ivar_browser.js" "$lab/storage-lab/pac-kernel/apple-ivars"
```

The paired runner includes this workload in `--startup`. The optional Node check runs the local browser logic against a minimal DOM. Open `ivar-browser.html` in the private output directory to explore the inheritance chain and filter fields, or use `ivar-index.tsv` for the complete catalog.
