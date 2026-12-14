# Test 10 · C runtime on the Razer

The [test program](runtime/probe.c) enters through `main(int argc, char **argv)`. It uses [libBoltC.a](runtime/bolt.c) and the [ARM64 startup object](runtime/start.c). It checks its arguments and parent PID, asks XNU for the OS type and page size, grows an allocation across a page boundary, reads an APFS file in seven-byte chunks and prints a line on the console. A successful result needs both the line and a zero exit code. The previous library, process, IPC and timer tests run on the same boot.

This is a static, single-threaded C subset. The allocator uses one anonymous mapping per allocation. The file opener and sysctl wrapper allow reads only. The test program contains no direct system calls. It has no dependency on Apple libSystem. Test 09's kernel, custom linker, three dynamic programs and libraries remain byte-identical.

The [target label](runtime/target.py) contains the product, version and build from the verified Apple restore manifest. This string identifies the intended software target. The running system is still the HakiOS test environment on Darwin. No files from the Apple restore archive are installed on the phone.

## Local checks

Use the [Test 09 environment](test09.md#reproduce-locally) and run in this directory. The manifest step reads a small part of the public archive. Omit it if the verified manifest is already present.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
out="$lab/usb-log10"
py="$lab/.venv/bin/python"
profile="../../../../.local/apollo-source-2026-12-13/UniXNU-apollo-ios27/os-profiles/ios-27.0.1-24A446/profile.toml"
"$py" -B runtime/manifest.py "$profile" "$lab/ios-inputs/24A446"
"$py" -B autotest.py "$lab" --runtime
"$py" -B runtime/control.py "$lab"
"$py" -B make.py "$lab" --runtime
clang -std=c11 -idirafter "$out" -DBOLT_RUNTIME -DBOLT_MULTI -DBOLT_DYNAMIC -DBOLT_ALIGNED -DBOLT_TIMER -DPID1_DIAG check_events.c -o "$out/check_events"
"$out/check_events"
"$py" -B check_client.py --runtime
"$py" -B checkpoint.py "$lab" --runtime
"$py" -B package_log.py "$lab" --runtime
```

Both QEMU modes passed. The Bolt loader rejected virtual hardware. The C program returned 0 for the verified target, 18 for an absent file, 22 for the wrong contents and 11 for a missing argument. The Mac rejected stale Test 09 output, a wrong page size, a wrong target and a failed program. The 11,900,928-byte image passed independent extraction and corruption checks. Its SHA-256 is `b4a53c5e2f6c9645200bd8a456f57a090925c7824aec5d0b69a0a6c605da63cc`.

For an installed Test 10, start `"$py" -B capture.py --runtime` on the trusted Mac. Connect directly. Choose **UEFI Boot Menu → Darwin XNU** and tap either volume key one second into the yellow prompt. The diagnostic halts, sends POST and schedules one restart. Leave both keys alone for eight seconds at that prompt to start the regular shell.
