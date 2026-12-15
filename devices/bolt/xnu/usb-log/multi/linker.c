// Test 09. Two known ARM64 dylibs, classic non-lazy pointer binds and a
// single regular function export per library. All images live in the RAM disk.
#include "init.h"
#ifdef PAIRED_LAYOUT
#include "runtime.h"
#endif
typedef unsigned char byte;
typedef struct { uint32_t magic,cpu,subtype,type,count,bytes,flags,reserved; } Header;
typedef struct { uint32_t kind,size; } Cmd;
typedef struct {
    Cmd c;
    char name[16];
    uint64_t address,extent,offset,bytes;
    uint32_t maxprot,prot,sections,flags;
} Segment;
typedef struct {
    Cmd c;
    uint32_t rebase,rebases,bind,binds,weak,weaks,lazy,lazies,exports,export_size;
} Info;
#ifdef BOLT_CLASS_LIBRARY
enum { APP, BOLT, STAGE, CLASSES, COUNT };
#elif defined(BOLT_WITNESS_RPATH)
enum { APP, BOLT, STAGE, WITNESS, COUNT };
#else
enum { APP, BOLT, STAGE, COUNT };
#endif
enum { PAGE=16384, SYS_PROTECT=74, SYS_MAP=197, SYS_SEEK=199 };
typedef struct {
    byte *base;
    const Info *info;
#ifdef BOLT_CLASS_LIBRARY
    unsigned chains;
#endif
#ifdef BOLT_WITNESS_RPATH
    // The sibling is an alternative. Keep the original two-edge limit.
    unsigned dep[2],ndep,entry,state;
#else
    unsigned dep[COUNT-1],ndep,entry,state;
#endif
} Image;
static Image images[COUNT];

__asm__(".globl _start\n_start:\n\tmov x1, sp\n\tand sp, x1, #-16\n\tldr x0, [x1]\n\tb _link_test\n");

#ifdef BOLT_WITNESS_RPATH
// Only the paired RAM-root build uses this sibling library. The first
// argument to _start is the program header, x1 is the original XNU stack.
#define WITNESS_FILE "libWitnessContract.dylib"
static const char *witness_sibling;
static const char *sibling_path(const uint64_t *stack) {
    // These fixtures have one argument and an empty environment. Use
    // XNU's executable_path entry, never argv[0] or a search environment.
    if(stack[1]!=1 || !stack[2] || stack[3] || stack[4] || !stack[5]) return 0;
    const char *key="executable_path=/bin/";
    const char *source=(const char *)stack[5];
    while(*key) if(*source++!=*key++) return 0;
    if(!*source) return 0;
    for(unsigned n=0;source[n];n++)
        if(n>=63 || !((source[n]>='a' && source[n]<='z') || source[n]=='_')) return 0;
    // /bin is the only admitted executable directory in this RAM root.
    return "/bin/" WITNESS_FILE;
}
#endif

static const char *path(unsigned id) {
#ifdef BOLT_WITNESS_RPATH
    if(id==WITNESS) return "@rpath/" WITNESS_FILE;
#endif
#ifdef BOLT_CLASS_LIBRARY
    if(id==CLASSES) return "/usr/lib/libClasses.dylib";
#endif
    return id==BOLT ? "/usr/lib/libBolt.dylib" : "/usr/lib/libStage.dylib";
}
static int match(const byte *p,const byte *end,const char *s) {
    while(p<end && *p==(byte)*s) {
        if(!*p) return 1;
        ++p; ++s;
    }
    return 0;
}

#ifdef BOLT_CONST_LAYOUT
#include "constant_layout.h"
#ifdef BOLT_OFFSET_CHAIN
#include "offset_chain.h"
#endif
#endif

// This build has contiguous 16 KiB segments. Keep the file bounds and the
// virtual layout identical so PC-relative library calls see the bound data.
static int parse(unsigned id,byte *base,size_t length) {
    const Header *h=(const Header *)base;
    Image *im=&images[id];
    unsigned data=id!=BOLT, seg=0, identity=0;
#ifdef BOLT_WITNESS_RPATH
    unsigned runpaths=0, witness_imports=0;
    if(id==WITNESS) data=0; // Same read-only leaf layout as libBolt.
#endif
#ifdef BOLT_CONST_LAYOUT
    static const Segment *parts[5]; // single main image, as for images[APP]
    unsigned split=0;
#endif
    unsigned link=(2+data)*PAGE;
    if(!base || length<=link || length>link+PAGE || h->magic!=0xfeedfacf ||
       h->cpu!=0x0100000c || h->type!=(id==APP?2u:6u) ||
       h->bytes>PAGE-sizeof *h || h->count>32) return 0;
    const byte *p=base+sizeof *h,*end=p+h->bytes;
    im->base=base;
    for(unsigned i=0;i<h->count;i++) {
        if((size_t)(end-p)<sizeof(Cmd)) return 0;
        const Cmd *c=(const Cmd *)p;
        if(c->size<8 || c->size>(size_t)(end-p) || (c->size&7)) return 0;
#ifdef BOLT_CONST_LAYOUT
        if(split && i<5 && c->kind!=0x19) return 0;
        if(split && i==5) {
            if(c->kind!=0x80000034 || c->size!=16) return 0;
            const uint32_t *fix=(const uint32_t *)c;
            if(fix[2]!=parts[4]->offset || !fix[3] || fix[3]>parts[4]->bytes) return 0;
#ifdef BOLT_OFFSET_CHAIN
            if(plan_offsets(base,parts[1],parts[2],parts[4],fix[3])) {
                p+=c->size;
                continue; // still require the normal load-command and dependency checks
            }
#endif
            layout_error=127;
            return 0;
        }
        if(split && i>5 && (c->kind==0x19 || c->kind==0x80000022 ||
                             c->kind==0x80000034)) return 0;
#endif
        if(c->kind==0x19) {
            if(c->size<sizeof(Segment)) return 0;
            const Segment *s=(const Segment *)p;
            const byte *name=(const byte *)s->name;
#ifdef BOLT_CONST_LAYOUT
            if(id==APP && i==seg && i<5) {
                parts[i]=s;
                if(i==2 && match(name,name+16,"__DATA_CONST")) split=1;
            }
            if(split) {
                if(i>=5 || i!=seg || h->subtype || length!=4*PAGE) return 0;
                if(i==4 && !constant_layout(base,parts[0],parts[1],parts[2],parts[3],parts[4]))
                    return 0;
            } else
#endif
            if(id==APP && seg==0) {
                if(!match(name,name+16,"__PAGEZERO") || s->bytes || s->prot) return 0;
            } else {
                unsigned index=seg-(id==APP);
                if(index>1+data) return 0;
                unsigned text=index==0, last=index==1+data;
                unsigned offset=text?0:last?link:2*PAGE;
                unsigned prot=text?5:last?1:3;
                if(!match(name,name+16,text?"__TEXT":last?"__LINKEDIT":"__DATA") ||
                   s->offset!=offset || s->address!=(id==APP?0x100000000ULL:0)+offset ||
                   s->prot!=prot || s->extent!=s->bytes || s->bytes>length-offset) return 0;
                if(last) {
                    if(!s->bytes || (id!=APP && s->bytes!=length-link)) return 0;
                    length=link+s->bytes;
                } else if(s->bytes!=(text?2*PAGE:PAGE)) return 0;
            }
            seg++;
        } else if(c->kind==0x80000022) {
            if(im->info || c->size!=sizeof(Info)) return 0;
            im->info=(const Info *)p;
        } else if(c->kind==0x80000028) {
            if(id!=APP || c->size!=24 || im->entry || ((const uint64_t *)p)[1]!=PAGE) return 0;
            im->entry=PAGE;
#ifdef BOLT_WITNESS_RPATH
        } else if(c->kind==0x8000001c) { // LC_RPATH may follow LC_LOAD_DYLIB.
            if(id!=APP || c->size<=12 || ((const uint32_t *)p)[2]!=12 || runpaths ||
               !match(p+12,p+c->size,"@executable_path")) return 0;
            runpaths++;
#endif
        } else if(c->kind==12 || c->kind==13) {
            if(c->size<=24 || ((const uint32_t *)p)[2]!=24) return 0;
            unsigned n=BOLT;
            while(n<COUNT && !match(p+24,p+c->size,path(n))) ++n;
            if(n==COUNT) {
#ifdef BOLT_OFFSET_CHAIN
                // Report the first unavailable provider without admitting it.
                if(split && c->kind==12 && im->entry && im->ndep==1 && im->dep[0]==WITNESS &&
                   match(p+24,p+c->size,"/usr/lib/libSystem.B.dylib")) layout_error=128;
#endif
                return 0;
            }
            if(c->kind==13) {
                if(n!=id || identity++) return 0;
            } else {
#ifdef BOLT_WITNESS_RPATH
                if(n==WITNESS) {
                    if(id!=APP || witness_imports || !witness_sibling) return 0;
                    witness_imports++;
                }
#endif
                if(im->ndep>=sizeof(im->dep)/sizeof(im->dep[0])) return 0;
                im->dep[im->ndep++]=n;
            }
        } else if(c->kind==0x80000034) {
#ifdef BOLT_CLASS_LIBRARY
            const uint32_t *fix=(const uint32_t *)p;
            if(id!=APP || c->size!=16 || im->chains || fix[2]!=link || !fix[3]) return 0;
            im->chains=fix[3];
#else
            return 0;
#endif
        }
        p+=c->size;
    }
#ifdef BOLT_CLASS_LIBRARY
    if(im->chains) return p==end && seg==4 && !identity && im->entry && !im->info &&
        im->ndep==1 && im->dep[0]==CLASSES && im->chains<=length-link;
    for(unsigned i=0;i<im->ndep;i++) if(im->dep[i]==CLASSES) return 0;
#endif
#ifdef BOLT_WITNESS_RPATH
    if(witness_imports!=runpaths || (witness_imports && im->ndep!=1)) return 0;
#endif
#ifdef BOLT_CONST_LAYOUT
    if(split) return 0;
#endif
    const Info *f=im->info;
    if(p!=end || seg!=2+data+(id==APP) || identity!=(id!=APP) ||
       (id==APP && !im->entry) || !f || f->rebases || f->weaks || f->lazies ||
       f->exports<link || f->exports>=length || f->export_size>length-f->exports) return 0;
    if(!data) return !im->ndep && !f->binds;
    return im->ndep && f->bind==link && f->binds && f->binds<=length-link;
}

// Match the complete edge and decode the ULEB128 function offset from the leaf.
static byte *resolve(unsigned id,const char *name) {
    const Image *im=&images[id];
    const byte *p=im->base+im->info->exports, *end=p+im->info->export_size;
    if(im->state!=2 || end-p<3 || p[0] || p[1]!=1 || !match(p+2,end,name)) return 0;
    const byte *q=p+2;
    while(*q) q++;
    q++;
    if(end-q<8 || q[0]!=(unsigned)(q-p+1) || q[1]!=4 || q[2] || q[6] ||
       !(q[3]&128) || !(q[4]&128) || (q[5]&128)) return 0;
    unsigned offset=(q[3]&127) | ((q[4]&127)<<7) | (q[5]<<14);
    if(offset<PAGE || offset>=2*PAGE || (offset&3)) return 0;
    return im->base+offset;
}

static int bind_data(unsigned id) {
    Image *im=&images[id];
    const byte *p=im->base+im->info->bind,*end=p+im->info->binds;
    // Each regular bind advances by one pointer. The first explicitly sets
    // the __DATA segment ordinal and zero offset. Later slots are adjacent.
    unsigned seen=0;
    for(unsigned slot=0;slot<im->ndep;slot++) {
        if(p==end || *p++!=0x40) return 0;
        const char *name=(const char *)p;
        while(p<end && *p) ++p;
        if(end-p<4 || !*name || p[1]!=0x51 || (p[2]&0xf0)!=0x10) return 0;
        unsigned ordinal=p[2]&15;
        if(!ordinal || ordinal>im->ndep || (seen&(1u<<ordinal))) return 0;
        seen|=1u<<ordinal;
        p+=3;
        if(!slot) {
            if(end-p<3 || p[0]!=(id==APP?0x72:0x71) || p[1]) return 0;
            p+=2;
        }
        if(*p++!=0x90) return 0;
        byte *symbol=resolve(im->dep[ordinal-1],name);
        if(!symbol) return 0;
        ((byte **)(im->base+2*PAGE))[slot]=symbol;
    }
    if(p==end) return 0;
    while(p<end) if(*p++) return 0;
    return 1;
}

#ifdef BOLT_CLASS_LIBRARY
#include "class_image.h"
#include "messages.h"
#endif

static int load(unsigned id) {
    Image *im=&images[id];
    if(im->state==2) return 0;
    if(im->state) return 110; // dependency cycle
    im->state=1;
#ifdef BOLT_CLASS_LIBRARY
    if(id==CLASSES) return load_classes(im);
#endif
    if(id!=APP) {
        const char *file=path(id);
#ifdef BOLT_WITNESS_RPATH
        if(id==WITNESS) {
            if(!witness_sibling) return 111;
            file=witness_sibling;
        }
#endif
        long fd=syscall6(SYS_open,(long)file,0,0,0,0,0);
        if(fd<0) return 111;
        long size=syscall6(SYS_SEEK,fd,0,2,0,0,0);
        if(size<=2*PAGE || size>4*PAGE) return 112;
        long addr=syscall6(SYS_MAP,0,size,1,2,fd,0);
        syscall6(SYS_close,fd,0,0,0,0,0);
        if(addr<=0) return 113;
        if(!parse(id,(byte *)addr,size)) return 114;
        // File-backed, private. Only __TEXT is executable. Only __DATA is writable.
        if(syscall6(SYS_PROTECT,addr,2*PAGE,5,0,0,0)) return 115;
        if(im->ndep && syscall6(SYS_PROTECT,addr+2*PAGE,PAGE,3,0,0,0)) return 116;
    }
    for(unsigned i=0;i<im->ndep;i++) {
        int err=load(im->dep[i]);
        if(err) return err;
    }
#ifdef BOLT_CLASS_LIBRARY
    if(im->chains) {
        Image *lib=&images[CLASSES];
        if(!bind_messages(im->base,im->chains,lib->base,lib->base+lib->info->exports,
                          lib->info->export_size)) return 126;
    } else
#endif
    if(im->ndep && !bind_data(id)) return 117;
    im->state=2;
    return 0;
}
#ifdef BOLT_WITNESS_RPATH
__attribute__((noreturn)) void link_test(byte *base,const uint64_t *stack) {
    witness_sibling=sibling_path(stack);
#ifdef BOLT_CONST_LAYOUT
    if(witness_sibling) app_file=(const char *)stack[5]+sizeof("executable_path=")-1;
#endif
#else
__attribute__((noreturn)) void link_test(byte *base) {
#endif
    int result=0;
#ifdef PAIRED_LAYOUT
    result=layout_begin();
    int mapped=!result;
    if(mapped && !layout_inputs(base,0,1)) result=170;
#endif
    if(!result) result=parse(APP,base,4*PAGE)?load(APP):109;
#ifdef BOLT_CONST_LAYOUT
    if(result==109 && layout_error) result=layout_error;
#endif
#ifdef BOLT_CLASS_LIBRARY
    if(!result && images[CLASSES].state==2) initialize_classes(&images[CLASSES]);
#endif
#ifdef PAIRED_LAYOUT
    if(!result) result=layout_ready();
#endif
    if(!result) result=((int (*)(void))(base+images[APP].entry))();
#ifdef PAIRED_LAYOUT
    if(mapped) result=layout_finish(result);
#endif
    syscall6(SYS_exit,result,0,0,0,0,0);
    __builtin_unreachable();
}
