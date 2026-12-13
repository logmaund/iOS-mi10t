static void usb_poll_command(void) {}
static int starts_with(const char *s, const char *prefix) {
    while (*prefix) if (*prefix++ != *s++) return 0;
    return 1;
}
// Local UEFI entry. The payload is in this image's read-only section.
static efi_status stop_boot(const char *message) {
    print("STOP: %s\n", message);
    BS->stall(8000000);
    return EFI_ERROR_BIT | 3;
}
efi_status EFIAPI efi_main(efi_handle image, efi_system_table *st) {
    static const efi_guid gop_guid = EFI_GOP_GUID;
    ST=st;
    BS=st->bs;
    IMAGE=image;
    console_banner();
    print("XNU 12377 | one CPU | APFS in RAM\n");
    if(EFI_ERROR(BS->locate_protocol(&gop_guid,NULL,(void **)&GOP)) || !GOP ||
       !GOP->mode || !GOP->mode->info || !GOP->mode->fb_base)
        return stop_boot("GOP unavailable");
    SCREEN.base=GOP->mode->fb_base;
    SCREEN.width=GOP->mode->info->width;
    SCREEN.height=GOP->mode->info->height;
    SCREEN.stride=GOP->mode->info->pixels_per_scanline*4;
    print("Framebuffer %x, timer %d Hz, EL%d\n", SCREEN.base, READ_SYSREG(CNTFRQ_EL0), READ_SYSREG(CurrentEL)>>2);
#ifdef BOLT
    if(SCREEN.base!=platform_bolt.fb_base || SCREEN.width!=1440 || SCREEN.height!=2560 ||
       SCREEN.stride!=5760 || GOP->mode->info->pixel_format!=1 || GOP->mode->fb_size<0xe10000 ||
       READ_SYSREG(CNTFRQ_EL0)!=19200000)
        return stop_boot("Razer display or timer mismatch");
    PLAT=&platform_bolt;
    uint64_t cpu=READ_SYSREG(MPIDR_EL1)&0xffffff;
    if(cpu>0x700 || (cpu&255)) return stop_boot("Unexpected CPU affinity");
#else
    PLAT=&platform_qemu_virt;
#endif
    if((READ_SYSREG(CurrentEL)>>2)!=1) return stop_boot("EL1 required");
    print("Platform %s. Checking embedded kernel and RAM disk...\n",PLAT->name);
    // Compare the whole embedded XNUP against the packer's CRC before use.
    uint32_t hash=~0u;
    for(size_t i=0;i<PAYLOAD_MAX_SIZE;++i) {
        hash^=boot_blob[i];
        for(int j=0;j<8;j++) hash=(hash>>1)^(0xedb88320u & (0u-(hash&1u)));
    }
    if((~hash)!=PAYLOAD_CRC) return stop_boot("Payload CRC mismatch");
    struct payload_info pi;
    if(!parse_payload(&pi,0) || pi.kernel_size!=KERNEL_LENGTH || pi.ramdisk_size!=ROOT_LENGTH ||
       pi.usb_mode || pi.forced_base || pi.resident_rd || !str_eq(pi.cmdline,TEST_ARGS))
        return stop_boot("Bad kernel or RAM disk");
    BS->set_watchdog_timer(0,0,0,NULL);
    print("Starting XNU on %s\n", PLAT->name);
    if (!run_kernel(0,0)) return stop_boot("Kernel handoff failed");
    print("XNU returned. Restarting in 20 seconds.\n");
    BS->stall(20000000);
    reboot();
    return 0;
}
