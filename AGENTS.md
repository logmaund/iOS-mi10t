# Contributor credit and pass logging

Every agent, including reviewers and delegated agents, must use the shared [contributors and agent ledger](docs/AGENT-LEDGER.md) for every pass. This includes investigation, documentation, testing, unsuccessful attempts and work that changes no code.

1. Before starting, read the latest events and check for overlapping work. Add your name, model if known, role and personal contribution statement at the top if missing. Keep your own credit current. Use a distinct handle consistently and never speak for another contributor.
2. Append a **Started** event with your handle, a unique pass ID, goal and entry point. This serves as the shared ownership note. Each agent records their own work, even on a joint task.
3. Append **Update** events for significant findings, decisions, scope changes or blockers. Re-read the end before appending so concurrent entries survive. Append corrections under the same pass ID and preserve earlier events.
4. Before ending the pass, append **Completed**, **Blocked**, **Handed off** or **Stopped**. Include files changed or none, relevant commands, configuration, revisions and image hashes, checks and results, what remains unknown and the next observable step. Distinguish host, emulator and phone evidence. Name the next owner when handing off.

If the user explicitly forbids writes or the ledger is unavailable, provide the same credit and pass events in your report and flag them for later entry. Logging grants no additional permission to change files or access devices.

# Emulator testing

The user wants every emulator test run on both phone profiles, Apollo (Mi 10T) and Bolt (Razer Phone 2). Use the paired runner described in [devices/paired-qemu.md](devices/paired-qemu.md) for shared XNU tests. Keep the guest kernel and RAM disk identical within a pair. Save the profile, CPU and outcome for each boot.

When a legacy harness has only a single machine, add paired coverage for its workload before treating the result as shared. Record any hardware-specific checks or host-only tests separately. A QEMU result does not establish that a phone boots or that its peripherals work.
