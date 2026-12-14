// Fixed project-only fixture. No search paths or caller-supplied callbacks.
// The host checked these five builds against dyld_info before packaging.
typedef struct {
    unsigned id,size,crc,table,offsets[2];
} InitPlan;
static const InitPlan plans[]={
#include "constructors.inc"
};

typedef struct {
    const Byte *base;
    const InitPlan *plan;
    unsigned edge,phase;
} InitImage;

static unsigned read32(const Byte *p) {
    return (unsigned)p[0] | (unsigned)p[1]<<8 | (unsigned)p[2]<<16 | (unsigned)p[3]<<24;
}

static int prepare_image(InitImage *image,unsigned id) {
    const char *path=id ? "/usr/lib/libBeta.dylib" : "/usr/lib/libAlpha.dylib";
    const char *peer=id ? "/usr/lib/libAlpha.dylib" : "/usr/lib/libBeta.dylib";
    long fd=syscall6(SYS_open,(long)path,0,0,0,0,0);
    if(fd<0) return 124;
    long n=syscall6(SEEK,fd,0,2,0,0,0);
    long addr=n>3*PAGE && n<4*PAGE ? syscall6(MAP,0,n,1,2,fd,0) : -1;
    syscall6(SYS_close,fd,0,0,0,0,0);
    if(addr<=0) return 125;
    const Byte *base=(const Byte *)addr;
    unsigned crc=checksum(base,n);
    const InitPlan *plan=0;
    for(unsigned i=0;i<sizeof(plans)/sizeof(*plans);i++) {
        if(plans[i].id==id && plans[i].size==n && plans[i].crc==crc) plan=plans+i;
    }
    if(!plan || read32(base+2*PAGE)!=0) return 125;

    // The only possible extra dependency here is the other project library.
    unsigned pos=32,count=read32(base+16),len=read32(base+20),deps=0;
    if(count>64 || len>PAGE-32) return 126;
    for(unsigned i=0;i<count;i++) {
        if(32+len-pos<8) return 126;
        const Byte *cmd=base+pos;
        unsigned size=read32(cmd+4);
        if(size<8 || size>32+len-pos) return 126;
        if(read32(cmd)==12) {
            if(size<=24 || read32(cmd+8)!=24 || ++deps>2) return 126;
            if(!matches(cmd+24,cmd+size,deps==1 ? "/usr/lib/libSystem.B.dylib" : peer)) return 126;
        }
        pos+=size;
    }
    if(!deps || pos!=32+len || plan->table>2*PAGE-8) return 126;
    for(unsigned i=0;i<2;i++) {
        unsigned offset=read32(base+plan->table+4*i);
        if(offset!=plan->offsets[i] || offset<PAGE || offset>=plan->table || offset%4) return 126;
    }
    // Only the code page is executable. State is private to this process.
    if(syscall6(PROTECT,addr+PAGE,PAGE,5,0,0,0) ||
       syscall6(PROTECT,addr+2*PAGE,PAGE,3,0,0,0)) return 127;
#ifdef PAIRED_LAYOUT
    if(!layout_inputs(base,1,deps-1)) return 172;
#endif
    image->base=base;
    image->plan=plan;
    image->edge=deps==2;
    return 0;
}

enum { NEW_IMAGE, ACTIVE_IMAGE, DONE_IMAGE };
static int visit(InitImage *images,unsigned id,unsigned *receipt) {
    InitImage *image=images+id;
    if(image->phase==DONE_IMAGE) return 0;
    if(image->phase==ACTIVE_IMAGE) {
        REPORT("DYN cycle deferred");
        return 0;
    }
    image->phase=ACTIVE_IMAGE;
    if(image->edge) {
        int error=visit(images,1-id,receipt);
        if(error) return error;
    }
    const volatile unsigned *state=(const volatile unsigned *)(image->base+2*PAGE);
    for(unsigned i=0;i<2;i++) {
        typedef void (*Constructor)(void);
        unsigned offset=read32(image->base+image->plan->table+4*i);
        Constructor fn=(Constructor)ptrauth_sign_unauthenticated(
            image->base+offset,ptrauth_key_function_pointer,0);
        fn();
        if(*state!=(id ? (i ? 34u : 3u) : (i ? 12u : 1u))) return 128;
    }
    *receipt=*receipt*100+*state;
    image->phase=DONE_IMAGE;
    return 0;
}

static int initialize(Byte *app) {
    InitImage images[2]={{0}};
    unsigned receipt=0;
    for(unsigned id=0;id<2;id++) {
        int error=prepare_image(images+id,id);
        if(error) return error;
    }
    // The host verified the app's direct dependency order. Revisit both
    // roots to exercise the completed state even for a shared dependency.
    for(unsigned pass=0;pass<2;pass++) for(unsigned id=0;id<2;id++) {
        int error=visit(images,id,&receipt);
        if(error) return error;
    }
    if(receipt!=1234 && receipt!=3412) return 129;
    *(volatile unsigned *)(app+RECEIPT_OFFSET)=receipt;
    REPORT("DYN initialized once");
    return 0;
}
