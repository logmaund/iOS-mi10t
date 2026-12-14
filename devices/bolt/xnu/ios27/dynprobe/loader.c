// QEMU-only interpreter for the exact fixture produced by fixture.py.
// The host verifies the Mach-O records and emits a fixed plan. No search paths,
// arbitrary imports, external address inputs or writable executable mappings.
#include "init.h"
#ifdef PAIRED_LAYOUT
#include "runtime.h"
#endif
#include <ptrauth.h>
#include "slots.h"
#include "plan.h"

typedef unsigned char Byte;
enum { PAGE=16384, SEEK=199, MAP=197, PROTECT=74 };
enum { BAD_APP=109, NO_FILE=111, BAD_LENGTH, BAD_MAP, BAD_LIB, BAD_TEXT,
       BAD_DATA, BAD_TABLE, NO_DIVERSITY };
__asm__(".globl _start\n_start:\n\tmov x1, sp\n\tand sp, x1, #-16\n\tldr x0, [x1]\n\tb _start_test\n");

static long output;
#define REPORT(s) syscall6(SYS_write,output,(long)(s "\n"),sizeof(s),0,0,0)

// Detect an unexpected file in the private RAM root. The host independently
// verifies the exact files before each boot. This CRC is only a consistency check.
static uint32_t checksum(const Byte *p,unsigned n) {
    uint32_t crc=~0u;
    for(unsigned i=0;i<n;i++) {
        crc^=p[i];
        for(unsigned b=0;b<8;b++) crc=(crc>>1)^(0xedb88320u & (0u-(crc&1u)));
    }
    return ~crc;
}

// The fixture uses two format-1 import records and a 64-byte export trie.
// Only the _bolt_ prefix and the two declared terminal types are supported.
static int matches(const Byte *p,const Byte *end,const char *s) {
    while(p<end && *p==(Byte)*s) {
        if(!*p) return 1;
        ++p; ++s;
    }
    return 0;
}

#ifdef CLASS_TEST
#include "class_loader.h"
#endif

#ifdef STARTUP_TEST
#include "startup.h"
#endif

#ifdef RELAY_TEST
#include "relay.h"
#endif

static unsigned resolve(const Byte *app,const Byte *lib,uint64_t slot,const char *symbol) {
    unsigned index=slot&0xffffff;
    if(index>=2 || slot>>62!=3) return 0;
    const Byte *fixups=app+3*PAGE;
    uint32_t record=((const uint32_t *)(fixups+80))[index];
    if((record&511)!=2 || record>>9>=24) return 0;
    const Byte *name=fixups+88+(record>>9);
    if(!matches(name,fixups+112,symbol)) return 0;
    const Byte *trie=lib+2*PAGE+48;
    if(trie[0] || trie[1]!=1 || !matches(trie+2,trie+9,"_bolt_") || trie[9]!=32 ||
       trie[32] || trie[33]!=3) return 0;
    unsigned at=34;
    for(unsigned i=0;i<3;i++) {
        unsigned start=at;
        while(at<64 && trie[at]) at++;
        if(at>=63) return 0;
        unsigned pos=trie[at+1];
        at+=2;
        if(!matches(trie+start,trie+64,symbol+6)) continue;
        if(pos<10 || pos>26) return 0;
        const Byte *q=trie+pos;
        if(q[0]!=4 || q[1] || !(q[2]&128) || !(q[3]&128) || q[4]!=1 || q[5]) return 0;
        return (q[2]&127) | ((q[3]&127)<<7) | (1u<<14);
    }
    return 0;
}

static int run_test(Byte *app) {
    if(!app || checksum(app,APP_SIZE)!=APP_CRC) return BAD_APP;
    volatile Table *slots=(volatile Table *)(app+TABLE_OFFSET);
    const uint64_t *chain=(const uint64_t *)(app+TABLE_OFFSET);
    for(unsigned i=0;i<sizeof(Table)/8;i++) if(chain[i]!=expected[i]) return BAD_TABLE;
#ifdef PAIRED_LAYOUT
    if(!layout_inputs(app,1,3)) return 170;
#endif
    REPORT("DYN format 12 verified");
#ifdef RELAY_TEST
    int error=check_route();
    if(error) return error;
#endif
    long fd=syscall6(SYS_open,(long)"/usr/lib/libProbe.dylib",0,0,0,0,0);
    if(fd<0) return NO_FILE;
    long length=syscall6(SEEK,fd,0,2,0,0,0);
    long addr=length==LIB_SIZE ? syscall6(MAP,0,length,1,2,fd,0) : -1;
    syscall6(SYS_close,fd,0,0,0,0,0);
    if(length!=LIB_SIZE) return BAD_LENGTH;
    if(addr<=0) return BAD_MAP;
    const Byte *lib=(const Byte *)addr;
    uint32_t crc=checksum(lib,LIB_SIZE);
    if(crc!=LEAF2_CRC && crc!=LEAF4_CRC) return BAD_LIB;
#ifdef PAIRED_LAYOUT
    if(!layout_inputs(lib,1,0)) return 171;
#endif
    unsigned value=resolve(app,lib,chain[0],"_bolt_value");
    unsigned bias=resolve(app,lib,chain[2],"_bolt_bias");
    if(!value || !bias || value!=resolve(app,lib,chain[1],"_bolt_value")) return BAD_LIB;
    if(crc==LEAF2_CRC) {
        if(value!=LEAF2_VALUE_OFFSET || bias!=LEAF2_BIAS_OFFSET) return BAD_LIB;
        REPORT("DYN resolved original");
    } else {
        if(value!=LEAF4_VALUE_OFFSET || bias!=LEAF4_BIAS_OFFSET) return BAD_LIB;
        REPORT("DYN resolved reordered");
    }
    if(syscall6(PROTECT,addr,2*PAGE,5,0,0,0)) return BAD_TEXT;

    // Only the fixed, host-verified project symbols are eligible for the
    // compiler's normal function pointer ABI. Typed stores apply the slot rules.
    Function fn=(Function)ptrauth_sign_unauthenticated(lib+value,ptrauth_key_function_pointer,0);
    Function local=(Function)ptrauth_sign_unauthenticated(app+ADJUST_OFFSET,ptrauth_key_function_pointer,0);
    slots->plain=fn;
    slots->bound=fn;
    slots->data=(Data)(lib+bias);
    slots->local=local;
    slots->rebased=local;
    slots->tagged=local;
    slots->constant=(Data)(app+LOCAL_BIAS_OFFSET);
    // The additional fields cover every distinct policy in the local inventory.
    // Each assignment uses one of the same four project symbols.
    const int *imported_data=(Data)(lib+bias);
    const int *local_data=(Data)(app+LOCAL_BIAS_OFFSET);
#include "assign.inc"
#ifdef CLASS_TEST
    int class_error=exercise_objc(app);
    if(class_error) return class_error;
#endif
#ifdef STARTUP_TEST
    int startup_error=initialize(app);
    if(startup_error) return startup_error;
#endif
    if(syscall6(PROTECT,(long)slots,PAGE,1,0,0,0)) return BAD_DATA;
    const volatile uint64_t *words=(const volatile uint64_t *)slots;
    if(words[0]==words[1] && words[3]==words[4] && words[4]==words[5]) return NO_DIVERSITY;
    REPORT("DYN 10 binds 202 rebases read-only");
    typedef int (*Entry)(void);
    Entry entry=(Entry)ptrauth_sign_unauthenticated(app+ENTRY_OFFSET,ptrauth_key_function_pointer,0);
#ifdef PAIRED_LAYOUT
    int check=layout_ready();
    if(check) return check;
#endif
    return entry();
}

__attribute__((noreturn)) void start_test(Byte *app) {
    output=syscall6(SYS_open,(long)"/dev/console",2|0x20000,0,0,0,0);
#ifdef PAIRED_LAYOUT
    int result=output<0 ? 108 : layout_begin();
    if(!result) result=layout_finish(run_test(app));
#else
    int result=output<0 ? 108 : run_test(app);
#endif
    syscall6(SYS_exit,result,0,0,0,0,0);
    __builtin_unreachable();
}
