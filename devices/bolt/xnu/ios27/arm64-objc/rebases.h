// Classic ARM64 Mach-O pointer rebases for the project's small dylib.
// Only the two consecutive data pages and the operations emitted for them
// are supported. Every operand fits within a single 16 KiB page.
static unsigned operand(const byte **p,const byte *end) {
    if(*p==end) return PAGE;
    unsigned lo=*(*p)++;
    if(lo<128) return lo;
    if(*p==end || **p>=128) return PAGE;
    return (lo&127) | ((unsigned)*(*p)++<<7);
}
static int relocate_classes(byte *base,const Info *info) {
    const byte *p=base+info->rebase,*end=p+info->rebases;
    unsigned page=0,off=0,last=0,count=0,hash=2166136261u;
    if(p==end || *p++!=0x11) return 0; // SET_TYPE pointer
    while(p<end) {
        unsigned op=*p++,imm=op&15;
        if(!op) {
            while(p<end) if(*p++) return 0;
            return count==CLASS_POINTERS && hash==CLASS_SITE_HASH;
        }
        if((op&0xf0)==0x20) { // SET_SEGMENT_AND_OFFSET
            if(imm!=1 && imm!=2) return 0;
            page=(imm+1)*PAGE;
            off=operand(&p,end);
            if(off>=PAGE) return 0;
            continue;
        }
        if(!page) return 0;
        if((op&0xf0)==0x40) { // ADD_ADDR_IMM_SCALED
            off+=imm*8;
            if(off>=PAGE) return 0;
            continue;
        }
        unsigned times,skip=0;
        if((op&0xf0)==0x50) { // DO_REBASE_IMM_TIMES
            times=imm;
        } else if(op==0x60) { // DO_REBASE_ULEB_TIMES
            times=operand(&p,end);
        } else if(op==0x70 || op==0x80) {
            // DO_REBASE_ADD_ADDR_ULEB or DO_REBASE_ULEB_TIMES_SKIPPING_ULEB
            times=op==0x70 ? 1 : operand(&p,end);
            skip=operand(&p,end);
        } else return 0;
        if(!times || times>CLASS_POINTERS-count || skip>=PAGE) return 0;
        for(unsigned i=0;i<times;i++) {
            unsigned site=page+off;
            if(off>PAGE-8 || (off&7) || site<=last) return 0;
            uint64_t *slot=(uint64_t *)(base+site);
            if(*slot<PAGE || *slot>=4*PAGE) return 0;
            *slot+=(uint64_t)base;
            hash=(hash^site)*16777619u;
            count++;
            last=site;
            off+=8+skip;
        }
    }
    return 0;
}
