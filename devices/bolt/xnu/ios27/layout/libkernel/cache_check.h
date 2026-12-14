// Verify the relationship to the mounted iOS build using names and metadata.
// The code we run is statically linked from source, never from these mappings.
static int kernel_metadata(void) {
    static const char symbols[][32]={
        "___libkernel_init","___libkernel_init_late","_mach_init",
        "__mach_fork_child","_host_page_size"
    };
    // The SpringBoard probe already holds its direct export trie in slot 1.
    MUST(used==2 && libs[1].exports);
    libs[1].name=roots[0];
    int system=find_lib("/usr/lib/libSystem.B.dylib");
    MUST(system==2);
    for(W i=2;i<used;i++) MUST(parse(libs+i,6,0));
    MUST(used==44 && !failure);
    int kernel=find_lib("/usr/lib/system/libsystem_kernel.dylib");
    MUST(kernel>2 && used==44);
    for(W i=0;i<sizeof(symbols)/sizeof(*symbols);i++) {
        struct route route;
        MUST(provider(system,symbols[i],0,&route)==kernel && route.steps[0]=='L' &&
             route.targets[0]==kernel && route.steps[1]==0 && !failure);
    }
    MUST(init_images==4 && init_count==5 && objc_classes==64 && !objc_categories);
    say("LIBKERNEL cache 42 images, 5 initializer offsets, 64 class slots, digest ");
    say_number(init_hash); say("\n");
    say("LIBKERNEL libSystem reexports 5 startup symbols from libsystem_kernel\n");
    return 1;
}
