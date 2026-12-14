// The four exported names share prefixes in ld64.lld's export trie.
// This fixture has short edges with one-byte child offsets and regular
// leaves with three-byte ULEB addresses. No aliases or re-exports.
static unsigned class_export(const byte *start,unsigned size,const char *name) {
    const byte *end=start+size,*p=start;
    while(p<end) {
        unsigned terminal=*p++;
        if(terminal) {
            if(*name || terminal!=4 || end-p<5 || p[0] || p[4] ||
               !(p[1]&128) || !(p[2]&128) || (p[3]&128)) return 0;
            return (p[1]&127) | ((p[2]&127)<<7) | (p[3]<<14);
        }
        if(p==end || !*name) return 0;
        unsigned count=*p++,next=0;
        while(count--) {
            const byte *edge=p;
            while(p<end && *p) p++;
            if(p==edge || end-p<2 || !p[1] || p[1]>=128 || p[1]>=size) return 0;
            const char *rest=name;
            while(edge<p && (byte)*rest==*edge) { rest++; edge++; }
            if(edge==p) { name=rest; next=p[1]; break; }
            p+=2;
        }
        if(!next || start+next<=p) return 0;
        p=start+next;
    }
    return 0;
}

static int same_name(const byte *s,const byte *end,const char *name) {
    while(s<end && *s==(byte)*name) {
        if(!*s) return 1;
        s++; name++;
    }
    return 0;
}

// Only our four imports, ordered by their destination slots. Resolve the
// address from the library, then check its role independently of the name.
static byte *class_binding(byte *lib,const byte *exports,unsigned size,
                           const byte *name,const byte *end,unsigned slot) {
    // Keep the interpreter self-contained. A table of pointers here
    // would itself need relocation before the loader could use it.
    static const char names[4][24]={
        "_objc_msgSend","_run_probe","_OBJC_CLASS_$_BoltRoot","_OBJC_CLASS_$_BoltChild"
    };
    const char *wanted=names[slot];
    if(!same_name(name,end,wanted)) return 0;
    unsigned off=class_export(exports,size,wanted);
    if(slot<2) return off>=PAGE && off<2*PAGE && !(off&3) ? lib+off : 0;
    if(off!=3*PAGE+(slot-2)*80) return 0;
    return lib+off;
}

// Resolve both application selectors to the library's existing string
// identities. The runtime requires pointer equality even for super sends.
static byte *shared_selector(byte *lib,const byte *s,const byte *end) {
    if(!same_name(s,end,"probe:") && !same_name(s,end,"bias:")) return 0;
    byte *const *refs=(byte *const *)(lib+CLASS_SELREFS);
    byte *found=0;
    for(unsigned i=0;i<CLASS_SELECTORS;i++) {
        byte *candidate=refs[i];
        if(candidate<lib+PAGE || candidate>=lib+2*PAGE) return 0;
        if(!same_name(candidate,lib+2*PAGE,(const char *)s)) continue;
        if(found && found!=candidate) return 0;
        found=candidate;
    }
    return found;
}

// Single-page DYLD_CHAINED_PTR_64. The app has one __DATA chain with
// four adjacent imports followed by two selector VM addresses. Check all
// six slots before replacing any of them. The bind format has no addends.
static int bind_messages(byte *app,unsigned length,byte *lib,const byte *exports,unsigned size) {
    const uint64_t bind=1ULL<<63,next=4095ULL<<51,ordinal_mask=0xffffff;
    const byte *fix=app+3*PAGE,*end=fix+length;
    const uint32_t *header=(const uint32_t *)fix;
    if(length<=96 || header[0]!=0 || header[1]!=32 || header[2]!=80 || header[3]!=96 ||
       header[4]!=4 || header[5]!=1 || header[6]) return 0;
    const uint32_t *segments=header+8;
    if(segments[0]!=4 || segments[1] || segments[2] || segments[3]!=24 || segments[4]) return 0;
    const uint32_t *page=segments+6;
    if(page[0]!=24 || page[1]!=(2u<<16|PAGE) || page[2]!=2*PAGE || page[3] ||
       page[4] || page[5]!=1) return 0; // one page, start offset zero
    const uint32_t *imports=header+20;
    uint64_t *slots=(uint64_t *)(app+2*PAGE);
    byte *target[6];
    for(unsigned i=0;i<6;i++) {
        uint64_t word=slots[i];
        if(((word&next)>>51)!=(i==5 ? 0u : 2u)) return 0;
        if(i<4) {
            unsigned ordinal=word&ordinal_mask;
            if((word&~(next|ordinal_mask))!=bind || ordinal>=4) return 0;
            unsigned entry=imports[ordinal],offset=entry>>9;
            if((entry&511)!=1 || offset>=length-96) return 0;
            target[i]=class_binding(lib,exports,size,fix+96+offset,end,i);
        } else {
            uint64_t addr=word&~next;
            if(addr<0x100000000ULL+PAGE || addr>=0x100000000ULL+2*PAGE) return 0;
            target[i]=shared_selector(lib,app+(addr-0x100000000ULL),app+2*PAGE);
        }
        if(!target[i]) return 0;
    }
    if(target[0]==target[1] || target[4]==target[5]) return 0;
    for(unsigned i=0;i<6;i++) slots[i]=(uint64_t)target[i];
    return 1;
}
