// Included in the test root only, after the shell's run() function.
static int
bolt_selected(void)
{
    char args[1024];
    if (!sysctl_string("kern.bootargs", args, sizeof(args))) return 0;
    for (char *p = args; *p;) {
        while (*p == ' ') ++p;
        char *word = p;
        while (*p && *p != ' ') ++p;
        if (*p) *p++ = 0;
        if (same(word, "bolt_diag=5")) return 1;
    }
    return 0;
}

static void
bolt_check(void)
{
    if (!bolt_selected() || syscall6(SYS_getpid,0,0,0,0,0,0) != 1) return;
    char process[] = "fork", pipe_test[] = "pipe bolt04", port[] = "mach 64";
    say("BOLT05 BEGIN PID 1\n");
    run(process);
    char child[] = "fork /bin/bolt-child";
    say("BOLT05 exec /bin/bolt-child\n");
    run(child);
    run(pipe_test);
    run(port);
    say("BOLT05 checking kqueue timer\n");
    extern void bolt_kevent(int, char **);
    char *args[] = {"kevent","2",NULL};
    bolt_kevent(2,args);
    say("BOLT05 END PID 1\n");
    // This image has only an in-memory root. HakiOS halt_all_cpus returns to the loader.
    enum { SYS_reboot_local=55, halt_quick=0x08 | 0x400 };
    syscall6(SYS_reboot_local,halt_quick,0,0,0,0,0);
    say("BOLT05 halt failed\n");
}
