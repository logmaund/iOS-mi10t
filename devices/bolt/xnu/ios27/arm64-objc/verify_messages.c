// Host verification of the guest's 36-slot binding operation. Operates
// entirely on heap copies of the project fixtures and never calls their code.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char byte;
enum { PAGE=16384 };
typedef struct { unsigned bytes,crc; } ClassFile;
typedef struct { uint32_t cmd,size,rebase,rebases,bindings[6],exports,length; } Info;
#include "class_layout.h"
#include "rebases.h"
#include "messages.h"

static size_t read_image(const char *name,byte *base,unsigned pages) {
    FILE *f=fopen(name,"rb");
    if(!f) return 0;
    size_t n=fread(base,1,pages*PAGE,f);
    fclose(f);
    return n;
}

int main(int argc,char **argv) {
    if(argc!=4) return 1;
    byte *app=malloc(4*PAGE),*copy=malloc(4*PAGE),*lib=malloc(5*PAGE);
    if(!app || !copy || !lib) return 2;
    size_t n=read_image(argv[1],app,4),m=read_image(argv[2],lib,5);
    unsigned length=(unsigned)strtoul(argv[3],0,10);
    if(n<=3*PAGE || length<=SYMBOLS || length>n-3*PAGE || m<=4*PAGE || m!=files[0].bytes) return 3;
    Info info;
    memcpy(&info,lib+CLASS_INFO,sizeof(info));
    if(info.rebase!=4*PAGE || info.rebases>m-info.rebase ||
       info.exports>=m || info.length>m-info.exports || !relocate_classes(lib,&info)) return 4;
    byte *trie=lib+info.exports;
    memcpy(copy,app,n);
    if(!bind_messages(copy,length,lib,trie,info.length)) return 5;
    unsigned stop=2*PAGE+8*APP_SLOTS;
    if(memcmp(app,copy,2*PAGE) || memcmp(app+stop,copy+stop,n-stop)) return 6;
    for(unsigned i=0;i<APP_SLOTS;i++) {
        uintptr_t addr;
        memcpy(&addr,copy+2*PAGE+8*i,8);
        if(addr<(uintptr_t)lib || addr>=(uintptr_t)lib+m) return 7;
        printf("%lu\n",(unsigned long)(addr-(uintptr_t)lib));
    }

    // Keep the library fixed and vary one property of the app at a time.
    // Even a failure in the last slot must leave the entire chain intact.
    for(unsigned i=0;i<10;i++) {
        memcpy(copy,app,n);
        uint32_t *fix=(uint32_t *)(copy+3*PAGE);
        uint64_t *slots=(uint64_t *)(copy+2*PAGE);
        unsigned bytes=length,extent=info.length;
        switch(i) {
            case 0: fix[4]--; break;             // missing import
            case 1: fix[15]=0x1000; break;     // wrong page shape
            case 2: fix[20]=2; break;           // wrong library
            case 3: slots[0]^=1; break;         // wrong function
            case 4: slots[3]^=1ULL<<52; break;  // early end
            case 5: slots[APP_SLOTS-1]=slots[APP_BINDS]&0xfffffffffULL; break; // duplicate selector
            case 6: bytes=SYMBOLS+(fix[20+APP_BINDS-1]>>9)+1; break;             // truncated final name
            case 7: extent=3; break;            // truncated export trie
            case 8: slots[SLOT_META]=slots[SLOT_BASE]; break;  // class instead of metaclass
            case 9: slots[SLOT_ROOT]=slots[SLOT_CHILD]; break; // child in parent slot
        }
        byte before[8*APP_SLOTS];
        memcpy(before,slots,sizeof(before));
        if(bind_messages(copy,bytes,lib,trie,extent) || memcmp(before,slots,sizeof(before))) return 10+i;
    }
    free(app); free(copy); free(lib);
    return 0;
}
