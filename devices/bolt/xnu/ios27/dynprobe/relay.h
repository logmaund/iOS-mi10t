// Read only the metadata of our two project-built intermediary libraries.
// Their fixed ABI has exactly two dependency commands and single-byte trie
// lengths, offsets and ordinals. No intermediary is ever mapped executable.
#include "routes.h"

static uint32_t field(const Byte *p) {
    return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24;
}

typedef struct { const Byte *trie; unsigned length; } Exports;

static int metadata(const char *file,const char *target,int whole,Exports *exports) {
    long fd=syscall6(SYS_open,(long)file,0,0,0,0,0);
    if(fd<0) return 122;
    long size=syscall6(SEEK,fd,0,2,0,0,0);
    long addr=(size>2*PAGE && size<3*PAGE) ? syscall6(MAP,0,size,1,2,fd,0) : -1;
    syscall6(SYS_close,fd,0,0,0,0,0);
    if(addr<=0) return 123;
    const Byte *b=(const Byte *)addr;
    uint32_t crc=checksum(b,size);
    if(whole) {
        if(!((size==LIBRELAY_SIZE && crc==LIBRELAY_CRC) ||
             (size==ORDINARY_SIZE && crc==ORDINARY_CRC))) return 123;
    } else if(!((size==LIBBRIDGE_SIZE && crc==LIBBRIDGE_CRC) ||
                (size==PARTIAL_SIZE && crc==PARTIAL_CRC))) return 123;
    unsigned count=field(b+16),pos=32,n=field(b+20),deps=0;
    if(field(b)!=0xfeedfacf || field(b+12)!=6 || n>PAGE-32 || count>64) return 123;
    for(unsigned i=0;i<count;i++) {
        if(32+n-pos<8) return 123;
        const Byte *cmd=b+pos;
        unsigned kind=field(cmd),len=field(cmd+4);
        if(len<8 || len>32+n-pos) return 123;
        if(kind==12 || kind==0x8000001f) {
            if(len<=24 || field(cmd+8)!=24) return 123;
            if(++deps==2) {
                if(!matches(cmd+24,cmd+len,target)) return 123;
                if(kind!=(whole?0x8000001fu:12u)) return 120;
            }
        } else if(kind==0x80000033) {
            if(len!=16 || exports->trie) return 123;
            unsigned off=field(cmd+8),length=field(cmd+12);
            if(off<2*PAGE || off>=size || !length || length>size-off || length>=128) return 123;
            exports->trie=b+off;
            exports->length=length;
        }
        pos+=len;
    }
    return (pos==32+n && deps==2 && exports->trie) ? 0 : 123;
}

// A named forwarding record must identify the second library and retain the
// requested spelling. Ordinary exports and absent symbols are not forwards.
static int forwards(const Exports *e,const char *name) {
    const Byte *b=e->trie;
    unsigned at=0,n=e->length;
    for(unsigned depth=0;depth<12;depth++) {
        if(at>=n) return 0;
        unsigned len=b[at++];
        if(len>n-at) return 0;
        if(!*name) return len==3 && b[at]==8 && b[at+1]==2 && !b[at+2];
        at+=len;
        if(at>=n) return 0;
        unsigned children=b[at++],found=0;
        for(unsigned i=0;i<children;i++) {
            unsigned start=at;
            while(at<n && b[at]) at++;
            if(at==start || at+1>=n) return 0;
            unsigned j=0;
            while(start+j<at && name[j] && (Byte)name[j]==b[start+j]) j++;
            if(start+j==at) {
                name+=j;
                at=b[at+1];
                found=1;
                break;
            }
            at+=2;
        }
        if(!found) return 0;
    }
    return 0;
}

static int check_route(void) {
    Exports relay={0},bridge={0};
    int error=metadata("/usr/lib/libRelay.dylib","/usr/lib/libBridge.dylib",1,&relay);
    if(error) return error;
    REPORT("DYN whole-library re-export");
    error=metadata("/usr/lib/libBridge.dylib","/usr/lib/libProbe.dylib",0,&bridge);
    if(error) return error;
    if(!forwards(&bridge,"_bolt_value") || !forwards(&bridge,"_bolt_bias")) return 121;
    REPORT("DYN two named re-exports");
    return 0;
}
