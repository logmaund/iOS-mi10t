# Razer USB Test 06

Test 05 stopped at the kqueue timer check on a repeat run. Both preflight transfers completed, followed by 45-second POST timeouts with zero bytes. Test 04's Razer log reported timer interrupt 27. Test 06 changes the interrupt selection for Bolt and retains the Test 05 APFS disk, the one-CPU setting and the 1.5 GiB limit.

## Timer selection

The Razer 3379 kernel source, arch/arm64/boot/dts/qcom/sdm845.dtsi lines 798–803, specifies the timer PPIs in order 1, 2, 3, 0 at 19.2 MHz. The [Linux SDM845 tree](https://github.com/torvalds/linux/blob/master/arch/arm64/boot/dts/qcom/sdm845.dtsi) agrees. The [timer binding](https://github.com/torvalds/linux/blob/master/Documentation/devicetree/bindings/timer/arm,arch_timer.yaml) assigns the third entry to the EL1 virtual timer. The [GICv3 interrupt mapping](https://github.com/torvalds/linux/blob/master/drivers/irqchip/irq-gic-v3.c) adds 16 for a PPI. This gives INTID 19. The HakiOS log calls the absolute INTID a PPI.

The [selector](bolt_timer.h) requires the exact loader board name bolt, distributor at 0x17a00000 and redistributor region at 0x17a60000. The kernel uses the chosen ID for the interrupt mask, priority, handler and diagnostic. Other boards retain 27. A matching timer message alone cannot establish delivery. The [capture helper](capture.py) requires the actual user program results as well.

## Reproduction

Use the same local environment as [Test 05](test05.md) and its archived root. Run in this directory. The Test 06 firmware identifies itself as boltlog06. Its program still prints BOLT05. The packager checks the reviewed EFI hash. A new kernel timestamp changes this digest.

```sh
umask 077
lab="$HOME/.local/share/bolt-xnu"
out="$lab/usb-log06"
py="$lab/.venv/bin/python"
"$py" -B kernel.py "$lab" --bolt-timer
"$py" -B ../package.py "$out/payload"
"$py" -B ../compress.py "$out/payload"
"$py" -B make.py "$lab" --bolt-timer
clang -std=c11 -Wall -Wextra -Werror check_timer.c -o "$out/check_timer"
"$out/check_timer"
clang -std=c11 -idirafter "$out" -DBOLT_TIMER -DPID1_DIAG check_events.c -o "$out/check_events"
"$out/check_events"
"$py" -B check_client.py --bolt-timer
"$py" -B checkpoint.py "$lab" --bolt-timer
"$py" -B package_log.py "$lab" --bolt-timer
```

Use `"$py" -B capture.py --bolt-timer` on a trusted Mac before selecting Darwin XNU. Tap either volume key after one second at the yellow USB TEST 06 prompt. For normal boot leave the keys alone. Keep raw captures private.

## December 13, 2026

The host selector tests passed for Bolt, for other boards and for missing or mismatched fields. QEMU reported INTID 27, completed the user tests in diagnostic mode and reached the shell on a separate normal boot. Simulated USB events, host framing and independent EFI extraction passed. The image is 11,896,832 bytes with SHA-256 `8e8055c0a61906bb06833524bd616545a6a2e9d51f1a8392c8f501f836bb359b`.

Fastboot reported a successful write of boot_b after an unsupported automatic super read. It selected B with seven retries and restarted. A remained marked successful and bootable. The private copies of the images, hashes and logs are in `~/.local/share/bolt-xnu/known-good/usb-log-test06`. The RAM disk matches the prior hardware build byte for byte.

### Physical result

The Mac received the complete transfer, including 22,631 bytes of kernel and console text. The capture kept its .partial extension because the test failed validation. It is archived under 20261213-182352-868178. The driver reported INTID 19. Two 50 ms events completed in 100 ms, the second executable returned 53, and the process exchanged 64 Mach messages. The pipe read zero bytes. The timer test separately reported a readable five-byte pipe.

The first host parser expected the child status to follow the exec message immediately. Additional kernel trace lines intervened. The revised parser accepts those lines and independently rejects the observed process crash. The child spawned to run echo died with signal 10. Its recorded ESR 0x9a000000 decodes to exception class 0x26, SP alignment in osfmk/arm64/proc_reg.h. The stack pointer ended in 0x48. Disassembling the test init from this exact RAM disk placed the fault at the first stack store of _start_with_stack. See [Test 07](test07.md).
