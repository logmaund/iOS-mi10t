# XPC object copies, type identity and one-shot replies

The `--xpc-objects` workload extends [anonymous endpoints and service recovery](xpc_endpoints.md) on the Bolt and Apollo QEMU profiles. The project uses XNU Mach messages and its own bounded encoding. The [client](xpc_objects_lab.h) and [requester](../../object_provider.h) run in separate guest processes.

## Value semantics

The [object implementation](xpc_objects.h) provides 13 process-local type identities. Dictionaries compare by key and arrays compare by position. Numeric equality requires matching types. A dictionary can contain an explicit null, and removing its key makes the dictionary unequal to the original.

The client copies a nested dictionary containing a UUID, date, array and 128-byte buffer. This exceeds the 100-byte message limit. It changes the last byte of the original buffer, restores it, reorders the original array and releases the original dictionary. The copy must still contain the original signed integer and all 128 bytes. Endpoints are retained by identity. Copying a live connection fails.

## Reply ownership

1. A service connects to the client's anonymous listener. It sends three requests before reading any replies. Each carries a sequence number, an explicit null and a Mach send-once right to a separate inbox.
2. The client copies each received dictionary. The copy compares equal but has no remote connection or right to reply. Only the original request can create a reply, and only once.
3. The client discards reply 3 and queues replies 2 and 1 in that order. Attempting delivery through the wrong connection leaves the right usable. A second send fails. The queue owns the encoded packet after submission.
4. The service checks the inbox, serial number and exact bytes of both answers against its own encoded values. Inbox 3 must receive `MACH_NOTIFY_SEND_ONCE`. The service acknowledges the outcome before the client closes the listener.

The [wire parser](../../value_wire.h) limits a message to six levels, 32 nodes and 100 bytes. Route data stays outside that encoding. Public XPC error objects and reply handoff to another process remain unimplemented.

## iOS 27 comparison

For the private 24A446 inputs, the two project interpreters each match 145 of 885 Core Foundation import names, up from 128. Six function names and eleven type names account for the increase. Within the 103 names that Core Foundation imports from libxpc, the match count rose from 61 to 78. All 25 remaining imports from that provider are strong. They include error objects, file descriptor transfer and reply handoff. The libxpc inventory remains at 84 of 328. These counts measure name overlap only. The workload exercises the project's implementation and does not run Apple's libxpc, Core Foundation or SpringBoard.

| Area | Remaining Mach-O names |
| --- | --- |
| Connection errors | `__xpc_error_connection_interrupted`, `__xpc_error_connection_invalid`, `__xpc_error_termination_imminent`, `__xpc_type_error` |
| Descriptors and replies | `_xpc_dictionary_set_fd`, `_xpc_dictionary_dup_fd`, `_xpc_dictionary_handoff_reply` |
| Values and descriptions | `__xpc_bool_true`, `_xpc_copy_description` |
| Bootstrap and lifetime | `_bootstrap_check_in`, `_bootstrap_look_up2`, `_bootstrap_register2`, `_bootstrap_strerror`, `_xpc_copy_bootstrap`, `_os_transaction_create` |
| Peer identity and entitlements | `_xpc_connection_copy_bundle_id`, `_xpc_connection_get_audit_token`, `_xpc_connection_get_egid`, `_xpc_connection_get_euid`, `_xpc_copy_entitlement_for_self`, `_xpc_copy_entitlement_for_token` |
| User sessions | `_xpc_connection_set_target_user_session_uid`, `_xpc_user_sessions_enabled`, `_xpc_user_sessions_get_foreground_uid`, `_xpc_user_sessions_get_session_uid` |

The next test can reuse the provider exit in the endpoint workload to check that a client receives an interruption, reconnects and distinguishes that event from permanent cancellation. The three-inbox test can then check whether handing off a reply still allows exactly one answer.

## Paired results

On December 14, 2026, two independent builds produced identical interpreters, provider and supervisor binaries, root images, RAM disks, import tables and measured library output. Each boot ran three clients. The counts below cover the three-request test across both builds.

| Profile | ARM64 | ARM64e | Boots | Requests | Matched replies | Drop notifications |
| --- | --- | --- | ---: | ---: | ---: | ---: |
| Bolt, Razer Phone 2 | Cortex-A55 and max | Cortex-A710 and max | 8 | 72 | 48 | 24 |
| Apollo, Mi 10T | Cortex-A76 and max | Cortex-A710 and max | 8 | 72 | 48 | 24 |

The host rejected 1,884 altered transcripts per build. For each interpreter, the [symbol checks](../../framework_controls.py) detected 17 omitted strong imports, 19 missing definitions and six removed call sites. The previous endpoint workload also passed eight fresh regression boots. These tests run on QEMU and leave the physical phones unchanged.

## Reproduction

From the fork root with the [paired setup](../../../../../../paired-qemu.md) and private read-only inputs available, run

```sh
lab="$HOME/.local/share/bolt-xnu"
suite=devices/bolt/xnu/ios27/layout
"$lab/.venv/bin/python" -Bu "$suite/test_layout.py" "$lab" --xpc-objects
"$lab/.venv/bin/python" -B "$suite/controls.py" "$lab" --xpc-objects
```

The paired runner includes this workload with `--startup`. Guest logs, input hashes and import tables stay under `$lab/storage-lab/pac-kernel/apple-xpc-objects`.
