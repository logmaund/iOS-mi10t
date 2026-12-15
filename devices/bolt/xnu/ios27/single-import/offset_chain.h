// A single-page DYLD_CHAINED_PTR_64_OFFSET plan for the signed ARM64 client.
// No authenticated formats, addends, weak imports, special ordinals or writes.
// The existing ObjC bind_messages handles format 2 and cannot bind this image.
enum { OFFSET_IMPORTS=15, OFFSET_SLOTS=18, OFFSET_SYMBOLS=80+4*OFFSET_IMPORTS };
typedef struct {
    unsigned slot, ordinal, library;
    const byte *symbol, *target;
} OffsetStep;

static int slot_in(const Segment *s,const char *section,unsigned offset,unsigned bytes) {
    // section_bounds has already checked every entry against the segment.
    const ConstSection *v=(const ConstSection *)(s+1);
    for(unsigned i=0;i<s->sections;i++) {
        const byte *name=(const byte *)v[i].name;
        if(match(name,name+16,section) && offset>=v[i].offset && v[i].bytes>=bytes &&
           offset-v[i].offset<=v[i].bytes-bytes) return 1;
    }
    return 0;
}

// Transcript checksum only. Signatures and input identity are checked separately.
static unsigned append_u32(unsigned sum,unsigned value) {
    for(unsigned i=0;i<4;i++) {
        sum=(sum^(byte)value)*16777619u;
        value>>=8;
    }
    return sum;
}

static int describe_steps(const OffsetStep *steps,const byte *base) {
    unsigned sum=2166136261u;
    for(unsigned i=0;i<OFFSET_SLOTS;i++) {
        const OffsetStep *s=steps+i;
        sum=append_u32(sum,s->slot);
        sum=append_u32(sum,s->library);
        sum=append_u32(sum,s->library?s->ordinal:(unsigned)(s->target-base));
        if(s->library) {
            const byte *name=s->symbol;
            do { sum=(sum^*name)*16777619u; } while(*name++);
        }
    }
    static char line[]="CHAIN offset64 plan 00000000\n";
    for(unsigned i=0;i<8;i++,sum>>=4) line[sizeof line-3-i]="0123456789abcdef"[sum&15];
    long fd=syscall6(SYS_open,(long)"/dev/console",O_WRONLY|0x20000,0,0,0,0);
    if(fd<0) return 0;
    long sent=syscall6(SYS_write,fd,(long)line,sizeof line-1,0,0,0);
    return !syscall6(SYS_close,fd,0,0,0,0,0) && sent==sizeof line-1;
}

static int plan_offsets(const byte *base,const Segment *text,const Segment *constant,
                        const Segment *link,unsigned length) {
    // Only read metadata in the previously checked read-only __LINKEDIT mapping.
    if(link->offset!=4*PAGE || length<=OFFSET_SYMBOLS || length>link->bytes) return 0;
    const byte *fix=base+link->offset;
    const uint32_t *h=(const uint32_t *)fix;
    if(h[0] || h[1]!=32 || h[2]!=80 || h[3]!=OFFSET_SYMBOLS ||
       h[4]!=OFFSET_IMPORTS || h[5]!=1 || h[6] || h[7]) return 0;
    const uint32_t *segs=h+8;
    if(segs[0]!=5 || segs[1] || segs[2] || segs[3]!=24 || segs[4] || segs[5]) return 0;
    const uint32_t *page=segs+6;
    if(page[0]!=24 || page[1]!=((6u<<16)|PAGE) || page[2]!=constant->offset ||
       page[3] || page[4] || page[5]!=1) return 0; // one page, start zero
    const uint32_t *imports=h+20;
    const byte *names=fix+OFFSET_SYMBOLS;
    unsigned name_bytes=length-OFFSET_SYMBOLS;
    if(names[0]) return 0;
    for(unsigned i=0;i<OFFSET_IMPORTS;i++) {
        unsigned record=imports[i],lib=record&511,first=record>>9;
        // Only strong, ordinary ordinals present in this image. These are
        // references, not authority to load either of the named libraries.
        if((lib!=1 && lib!=3) || !first || first>=name_bytes ||
           names[first-1] || names[first]!='_') return 0;
        unsigned end=first;
        while(end<name_bytes && names[end]) end++;
        if(end==name_bytes) return 0;
    }

    static OffsetStep steps[OFFSET_SLOTS]; // loader-private, no application writes
    unsigned offset=0, seen=0, rebases=0;
    for(unsigned i=0;i<OFFSET_SLOTS;i++) {
        if(offset>PAGE-8 || (offset&7)) return 0;
        OffsetStep *step=steps+i;
        unsigned slot=constant->offset+offset;
        if(!slot_in(constant,"__got",slot,8) && !slot_in(constant,"__const",slot,8)) return 0;
        uint64_t word=*(const uint64_t *)(base+slot);
        unsigned delta=((word>>51)&4095)*4;
        step->slot=slot;
        if(word>>63) {
            unsigned ordinal=word&0xffffff;
            if(((word>>24)&0x7ffffff) || ordinal>=OFFSET_IMPORTS) return 0;
            unsigned record=imports[ordinal];
            step->ordinal=ordinal;
            step->library=record&255;
            step->symbol=names+(record>>9);
            seen|=1u<<ordinal;
        } else {
            // The two untagged vmoffsets point into Swift type descriptors.
            uint64_t target=word&((1ULL<<51)-1);
            if(target>=2*PAGE || target<PAGE || (target&3) ||
               !slot_in(text,"__constg_swiftt",(unsigned)target,4) ||
               !slot_in(constant,"__const",slot,8)) return 0;
            step->library=0;
            step->target=base+target;
            rebases++;
        }
        if(i+1==OFFSET_SLOTS ? delta!=0 : delta<8 || delta>PAGE-8-offset) return 0;
        offset+=delta;
    }
    if(seen!=(1u<<OFFSET_IMPORTS)-1 || rebases!=2) return 0;
    long pid=syscall6(SYS_getpid,0,0,0,0,0,0);
    if(pid<=0 || !region(pid,base,2,1) || !region(pid,base,4,1)) return 0;
    layout_error=0;
    return describe_steps(steps,base);
}
