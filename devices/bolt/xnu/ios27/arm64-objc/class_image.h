// An optional reader for the exact project dylibs audited by fixtures.py.
// The ordinary C library path and its classic export lookup stay unchanged.
typedef struct { unsigned bytes,crc; } ClassFile;
#include "class_layout.h"
#include "rebases.h"

static unsigned checksum(const byte *base,long length) {
    unsigned hash=~0u;
    for(long i=0;i<length;i++) {
        hash^=base[i];
        for(int j=0;j<8;j++) hash=(hash>>1)^(0xedb88320u & (0u-(hash&1)));
    }
    return ~hash;
}

static int load_classes(Image *im) {
    long fd=syscall6(SYS_open,(long)path(CLASSES),0,0,0,0,0);
    if(fd<0) return 111;
    long n=syscall6(SYS_SEEK,fd,0,2,0,0,0);
    long address=n>4*PAGE && n<=5*PAGE ? syscall6(SYS_MAP,0,n,1,2,fd,0) : -1;
    syscall6(SYS_close,fd,0,0,0,0,0);
    if(address<=0) return 113;
    byte *base=(byte *)address;
    unsigned crc=checksum(base,n),known=0;
    for(unsigned i=0;i<sizeof(files)/sizeof(*files);i++)
        if(files[i].bytes==n && files[i].crc==crc) known++;
    if(known!=1) return 121;

    im->base=base;
    im->info=(const Info *)(base+CLASS_INFO);
    if(im->info->c.kind!=0x80000022 || im->info->c.size!=sizeof(Info) ||
       im->info->rebase!=4*PAGE || im->info->rebases>n-4*PAGE ||
       im->info->exports>=n || im->info->export_size>n-im->info->exports) return 122;
    if(syscall6(SYS_PROTECT,address+2*PAGE,2*PAGE,3,0,0,0)) return 123;
    if(!relocate_classes(base,im->info)) return 124;
    // Seal both class lists and the initializer pointer before any class code.
    if(syscall6(SYS_PROTECT,address+2*PAGE,PAGE,1,0,0,0) ||
       syscall6(SYS_PROTECT,address,2*PAGE,5,0,0,0)) return 125;
    im->state=2;
    return 0;
}

static void initialize_classes(const Image *im) {
    typedef void (*Constructor)(void);
    Constructor start=*(Constructor *)(im->base+CLASS_INIT);
    start();
}
