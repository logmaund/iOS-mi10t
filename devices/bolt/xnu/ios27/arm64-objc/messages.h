// The exported names share prefixes in ld64.lld's export trie.
// This fixture has one- and two-byte ULEB child offsets and regular
// exports with three-byte ULEB addresses. No aliases or re-exports.
static unsigned class_export(const byte *start,unsigned size,const char *name) {
    const byte *end=start+size,*p=start;
    while(p<end) {
        unsigned terminal=*p++;
        if(terminal) {
            // A terminal may also have children, e.g. _objc_retain_x19
            // shares an entire exported prefix with _objc_retain.
            if(terminal!=4 || end-p<5 || p[0] ||
               !(p[1]&128) || !(p[2]&128) || (p[3]&128)) return 0;
            if(!*name) return (p[1]&127) | ((p[2]&127)<<7) | (p[3]<<14);
            p+=terminal;
        }
        if(p==end || !*name) return 0;
        unsigned count=*p++,next=0;
        while(count--) {
            const byte *edge=p;
            while(p<end && *p) p++;
            if(p==edge || end-p<2) return 0;
            const byte *after=p+1;
            unsigned offset=operand(&after,end);
            if(!offset || offset>=size || offset==PAGE) return 0;
            const char *rest=name;
            while(edge<p && (byte)*rest==*edge) { rest++; edge++; }
            if(edge==p) { name=rest; next=offset; break; }
            p=after;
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

// The build checks import order against the host tools. The addresses
// come from the actual export trie. Validate classes against the class list.
static byte *class_binding(byte *lib,const byte *exports,unsigned size,
                           const byte *name,const byte *end,unsigned slot) {
    static const char names[APP_BINDS][32]=APP_NAMES; // no absolute pointers
    const char *wanted=names[slot];
    if(!same_name(name,end,wanted)) return 0;
    unsigned off=class_export(exports,size,wanted);
    if(!off || off>=4*PAGE) return 0;
    byte **classes=(byte **)(lib+2*PAGE);
    byte *object=0;
    if(slot==SLOT_CACHE) object=((byte **)classes[0])[2];
    else if(slot==SLOT_META) object=*(byte **)classes[0]; // NSObject metaclass
    else if(slot==SLOT_ROOT) object=classes[1];
    else if(slot==SLOT_CHILD) object=classes[2];
    else if(slot==SLOT_BASE) object=classes[0];
    else return off>=PAGE && off<2*PAGE && !(off&3) ? lib+off : 0;
    return lib+off==object ? object : 0;
}

// Resolve application selectors to the library's existing string
// identities. The runtime requires pointer equality even for super sends.
static byte *shared_selector(byte *lib,const byte *s,const byte *end) {
    if(!same_name(s,end,"probe:") && !same_name(s,end,"bias:") &&
       !same_name(s,end,"class") && !same_name(s,end,"self") &&
       !same_name(s,end,"isKindOfClass:")) return 0;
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
// adjacent imports followed by five selector VM addresses. Check all
// slots before replacing any of them. The bind format has no addends.
enum { APP_SLOTS=APP_BINDS+APP_SELECTORS, SYMBOLS=80+4*APP_BINDS };
static int bind_messages(byte *app,unsigned length,byte *lib,const byte *exports,unsigned size) {
    const uint64_t bind=1ULL<<63,next=4095ULL<<51,ordinal_mask=0xffffff;
    const byte *fix=app+3*PAGE,*end=fix+length;
    const uint32_t *header=(const uint32_t *)fix;
    if(length<=SYMBOLS || header[0]!=0 || header[1]!=32 || header[2]!=80 || header[3]!=SYMBOLS ||
       header[4]!=APP_BINDS || header[5]!=1 || header[6]) return 0;
    const uint32_t *segments=header+8;
    if(segments[0]!=4 || segments[1] || segments[2] || segments[3]!=24 || segments[4]) return 0;
    const uint32_t *page=segments+6;
    if(page[0]!=24 || page[1]!=(2u<<16|PAGE) || page[2]!=2*PAGE || page[3] ||
       page[4] || page[5]!=1) return 0; // one page, start offset zero
    const uint32_t *imports=header+20;
    uint64_t *slots=(uint64_t *)(app+2*PAGE);
    byte *target[APP_SLOTS];
    for(unsigned i=0;i<APP_SLOTS;i++) {
        uint64_t word=slots[i];
        if(((word&next)>>51)!=(i+1==APP_SLOTS ? 0u : 2u)) return 0;
        if(i<APP_BINDS) {
            unsigned ordinal=word&ordinal_mask;
            if((word&~(next|ordinal_mask))!=bind || ordinal>=APP_BINDS) return 0;
            unsigned entry=imports[ordinal],offset=entry>>9;
            if((entry&511)!=1 || offset>=length-SYMBOLS) return 0;
            target[i]=class_binding(lib,exports,size,fix+SYMBOLS+offset,end,i);
        } else {
            uint64_t addr=word&~next;
            if(addr<0x100000000ULL+PAGE || addr>=0x100000000ULL+2*PAGE) return 0;
            target[i]=shared_selector(lib,app+(addr-0x100000000ULL),app+2*PAGE);
        }
        if(!target[i]) return 0;
        for(unsigned j=0;j<i;j++) if(target[i]==target[j]) return 0;
    }
    for(unsigned i=0;i<APP_SLOTS;i++) slots[i]=(uint64_t)target[i];
    return 1;
}
