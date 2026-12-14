// QEMU experiment for our three project-built plain ARM64 Mach-O images.
// One 16 KiB data page per importing image. Never accept arm64e as ARM64.
#include "init.h"
typedef unsigned char U;
typedef uint32_t W;
typedef uint64_t Q;
enum { APP, BOLT, STAGE, COUNT };
enum { PAGE=16384, SEEK=199, MAP=197, PROTECT=74 };
enum { BAD_APP=109, CYCLE, NO_FILE, BAD_LENGTH, BAD_MAP, BAD_LIB, BAD_TEXT,
       BAD_DATA, BAD_CHAIN, UNSUPPORTED, NO_EXPORT };
typedef struct {
    U *base;
    const U *chain, *exports;
    W chain_size, export_size;
    W dependencies[2], count, reexports, state, entry;
} Image;
static Image images[COUNT];

__asm__(".globl _start\n_start:\n\tmov x1, sp\n\tand sp, x1, #-16\n\tldr x0, [x1]\n\tb _link_test\n");

static const char *library(W id) {
    return id==BOLT ? "/usr/lib/libBolt.dylib" : "/usr/lib/libStage.dylib";
}
static W half(const U *p) { return (W)p[0] | (W)p[1]<<8; }
static W word(const U *p) { return half(p) | half(p+2)<<16; }
static Q wide(const U *p) { return word(p) | (Q)word(p+4)<<32; }
static int match(const U *p,const U *end,const char *name) {
    while(p<end && *p==(U)*name) {
        if(!*p) return 1;
        ++p; ++name;
    }
    return 0;
}

static int parse(W id,U *base,W length) {
    const W has_data=id!=BOLT, link=(2+has_data)*PAGE;
    const Q preferred=id==APP ? 0x100000000ULL : 0;
    Image *im=&images[id];
    if(!base || length<=link || length>link+PAGE || word(base)!=0xfeedfacf ||
       word(base+4)!=0x100000c || word(base+8)!=0 || word(base+12)!=(id==APP?2u:6u) ||
       word(base+16)>32 || word(base+20)>PAGE-32) return 0;
    im->base=base;
    W pos=32,end=32+word(base+20),seg=0,identity=0,seen=0;
    for(W i=0;i<word(base+16);i++) {
        if(end-pos<8) return 0;
        const U *p=base+pos;
        W cmd=word(p),size=word(p+4);
        if(size<8 || size>end-pos || (size&7)) return 0;
        if(cmd==25) {
            if(size<72) return 0;
            if(id==APP && !seg) {
                if(!match(p+8,p+24,"__PAGEZERO") || wide(p+24) || wide(p+32)!=preferred ||
                   wide(p+48) || word(p+60)) return 0;
            } else {
                W k=seg-(id==APP);
                if(k>1+has_data) return 0;
                W last=k==1+has_data, offset=!k?0:last?link:2*PAGE;
                W prot=!k?5:last?1:3;
                Q bytes=wide(p+48);
                if(!match(p+8,p+24,!k?"__TEXT":last?"__LINKEDIT":"__DATA") ||
                   wide(p+24)!=preferred+offset || wide(p+40)!=offset ||
                   wide(p+32)!=bytes || bytes>length-offset || word(p+60)!=prot) return 0;
                if(last) {
                    if(!bytes || (id!=APP && length-link!=bytes)) return 0;
                    length=link+(W)bytes;
                } else if(bytes!=(!k?2*PAGE:PAGE)) return 0;
            }
            seg++;
        } else if(cmd==0x80000033 || cmd==0x80000034) {
            if(size!=16) return 0;
            W start=word(p+8),n=word(p+12);
            if(start<link || start>=length || !n || n>length-start) return 0;
            if(cmd==0x80000034) {
                if(im->chain || start!=link) return 0;
                im->chain=base+start;
                im->chain_size=n;
            } else {
                if(im->exports) return 0;
                im->exports=base+start;
                im->export_size=n;
            }
        } else if(cmd==0x80000028) {
            if(id!=APP || size!=24 || im->entry || wide(p+8)!=PAGE) return 0;
            im->entry=PAGE;
        } else if(cmd==12 || cmd==13 || cmd==0x8000001f) {
            if(size<=24 || word(p+8)!=24) return 0;
            W dep=BOLT;
            while(dep<COUNT && !match(p+24,p+size,library(dep))) dep++;
            if(dep==COUNT) return 0;
            if(cmd==13) {
                if(dep!=id || identity++) return 0;
            } else {
                if(im->count>=2 || (seen&(1u<<dep))) return 0;
                seen|=1u<<dep;
                if(cmd==0x8000001f) im->reexports|=1u<<dep;
                im->dependencies[im->count++]=dep;
            }
        } else if(cmd==0x80000022 || cmd==0x80000018 || cmd==0x80000023) return 0;
        pos+=size;
    }
    return pos==end && seg==2+has_data+(id==APP) && identity==(id!=APP) &&
           (id!=APP || im->entry) && im->chain && im->exports &&
           im->chain+im->chain_size<=im->exports && im->exports+im->export_size<=base+length &&
           (!!im->count)==has_data;
}

// Each fixture library exports one regular function. Follow only declared reexports.
static U *resolve(W id,const char *name,W visited) {
    if(!id || id>=COUNT || (visited&(1u<<id))) return 0;
    const Image *im=&images[id];
    const U *p=im->exports, *end=p+im->export_size;
    if(im->state!=2 || end-p<3 || p[0] || p[1]!=1) return 0;
    if(match(p+2,end,name)) {
        const U *q=p+2;
        while(*q) q++;
        q++;
        if(end-q<7 || q[0]!=q-p+1 || q[1]!=4 || q[2] || q[6] ||
           !(q[3]&128) || !(q[4]&128) || (q[5]&128)) return 0;
        W offset=(q[3]&127) | ((q[4]&127)<<7) | ((W)q[5]<<14);
        if(offset<PAGE || offset>=2*PAGE || (offset&3)) return 0;
        return im->base+offset;
    }
    for(W j=0;j<im->count;j++) {
        W dep=im->dependencies[j];
        if(im->reexports&(1u<<dep)) {
            U *symbol=resolve(dep,name,visited|(1u<<id));
            if(symbol) return symbol;
        }
    }
    return 0;
}

// Validate all metadata and collect the small set of replacements first.
// The encoded words remain intact until the complete page has passed.
static int chain(W id) {
    Image *im=&images[id];
    const U *b=im->chain;
    W n=im->chain_size,segments=2+(id!=BOLT)+(id==APP);
    if(n<28 || word(b) || word(b+20)!=1 || word(b+24)) return UNSUPPORTED;
    W starts=word(b+4),imports=word(b+8),names=word(b+12),count=word(b+16);
    if(count!=(id==APP?2u:id==STAGE?1u:0u) || starts<28 || names>n ||
       imports>names || count*4>names-imports || starts>imports ||
       imports-starts<4+segments*4 || word(b+starts)!=segments) return BAD_CHAIN;
    W rel=0;
    for(W i=0;i<segments;i++) {
        W v=word(b+starts+4+i*4);
        if(!v) continue;
        if(id==BOLT || i!=segments-2 || v<4+4*segments ||
           v>imports-starts || imports-starts-v<24) return BAD_CHAIN;
        rel=v;
    }
    if(!rel) return id==BOLT?0:BAD_CHAIN;
    const U *s=b+starts+rel;
    if(half(s+6)!=2) return UNSUPPORTED; // DYLD_CHAINED_PTR_64 only
    if(word(s)!=24 || half(s+4)!=PAGE || wide(s+8)!=2*PAGE ||
       word(s+16) || half(s+20)!=1) return BAD_CHAIN;
    W off=half(s+22),used=0,mask=0,rebases=0;
    Q values[3];
    W locations[3];
    for(;;) {
        if(used>=3 || off>PAGE-8 || (off&7)) return BAD_CHAIN;
        Q raw=wide(im->base+2*PAGE+off);
        W next=(raw>>51)&4095;
        locations[used]=off;
        if(raw>>63) {
            W index=raw&0xffffff;
            if(((raw>>24)&0x7ffffff) || index>=count || (mask&(1u<<index))) return BAD_CHAIN;
            W imp=word(b+imports+4*index),ordinal=imp&255,start=imp>>9;
            if(!ordinal || ordinal>im->count || imp&256 || start>=n-names) return BAD_CHAIN;
            const U *name=b+names+start,*end=b+n,*z=name;
            while(z<end && *z) z++;
            if(z==end || z==name) return BAD_CHAIN;
            U *value=resolve(im->dependencies[ordinal-1],(const char *)name,0);
            if(!value) return NO_EXPORT;
            values[used]=(Q)value;
            mask|=1u<<index;
        } else {
            Q preferred=id==APP?0x100000000ULL:0, address=raw&0xfffffffffULL;
            if((raw>>36)&0x7fff || address<preferred+PAGE ||
               address>=preferred+2*PAGE || address&3) return BAD_CHAIN;
            values[used]=(Q)(im->base+(address-preferred));
            rebases++;
        }
        used++;
        if(!next) break;
        off+=next*4;
    }
    if(mask!=(1u<<count)-1 || rebases!=(id==APP)) return BAD_CHAIN;
    for(W j=0;j<used;j++) *(Q *)(im->base+2*PAGE+locations[j])=values[j];
    return 0;
}

static int load(W id) {
    Image *im=&images[id];
    if(im->state==2) return 0;
    if(im->state) return CYCLE;
    im->state=1;
    if(id!=APP) {
        long fd=syscall6(SYS_open,(long)library(id),0,0,0,0,0);
        if(fd<0) return NO_FILE;
        long size=syscall6(SEEK,fd,0,2,0,0,0);
        if(size<=2*PAGE || size>4*PAGE) return BAD_LENGTH;
        long addr=syscall6(MAP,0,size,1,2,fd,0);
        syscall6(SYS_close,fd,0,0,0,0,0);
        if(addr<=0) return BAD_MAP;
        if(!parse(id,(U *)addr,size)) return BAD_LIB;
        if(syscall6(PROTECT,addr,2*PAGE,5,0,0,0)) return BAD_TEXT;
        if(im->count && syscall6(PROTECT,addr+2*PAGE,PAGE,3,0,0,0)) return BAD_DATA;
    }
    for(W i=0;i<im->count;i++) {
        int status=load(im->dependencies[i]);
        if(status) return status;
    }
    int status=chain(id);
    if(status) return status;
    im->state=2;
    return 0;
}
__attribute__((noreturn)) void link_test(U *base) {
    int status=parse(APP,base,4*PAGE)?load(APP):BAD_APP;
    if(!status) status=((int (*)(void))(base+images[APP].entry))();
    syscall6(SYS_exit,status,0,0,0,0,0);
    __builtin_unreachable();
}
