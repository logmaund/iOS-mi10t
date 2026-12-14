# Emulator testing

The user wants every emulator test run on both phone profiles, Apollo (Mi 10T) and Bolt (Razer Phone 2). Use the paired runner described in [devices/paired-qemu.md](devices/paired-qemu.md) for shared XNU tests. Keep the guest kernel and RAM disk identical within a pair. Save the profile, CPU and outcome for each boot.

When a legacy harness has only a single machine, add paired coverage for its workload before treating the result as shared. Record any hardware-specific checks or host-only tests separately. A QEMU result does not establish that a phone boots or that its peripherals work.
