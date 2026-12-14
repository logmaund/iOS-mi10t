// Read-only side index for 24A446. Target addresses are cache coordinates,
// never dereferenceable Class or IMP values in the interpreter.
typedef struct { const char *name; Q address,parent; } CacheClass;
static CacheClass class_index[4096];
static W indexed_count,spring_count;
static Q class_digest;
#ifdef LAB_METHODS
static Q method_addresses[3500];
#endif

static Q class_target(const U *p) {
    Q encoded=wide(p);
    return encoded?lowest+(encoded&0x3ffffffffULL):0;
}
static CacheClass *class_slot(const char *name) {
    W i=name_key(name)%4096;
    for(W n=0;n<4096;n++,i=(i+1)%4096) {
        CacheClass *entry=class_index+i;
        if(!entry->name || equal(entry->name,name)) return entry;
    }
    return NULL;
}
static const U *class_info(const U *cls,int meta) {
    const U *ro=view_at(class_target(cls+32)&~7ULL,32);
    if(!ro || (word(ro)&1)!=(W)meta || word(ro+4)>word(ro+8) || word(ro+8)>1048576)
        return NULL;
    return ro;
}
static int index_one_class(Q address) {
    const U *cls=view_at(address,40);
    MUST(cls && !(address&7));
    Q isa=class_target(cls),parent=class_target(cls+8);
    const U *meta=view_at(isa,40);
    MUST(meta && !(isa&7));
    const U *ro=class_info(cls,0),*mr=class_info(meta,1);
    MUST(ro && mr && class_target(ro+24)==class_target(mr+24));
    const U *bytes=view_at(class_target(ro+24),128);
    MUST(bytes && *bytes);
    const char *name=str_at(bytes,128,0);
    MUST(name);
    CacheClass *entry=class_slot(name);
    MUST(entry && !entry->name);
    *entry=(CacheClass){name,address,parent};
#ifdef LAB_METHODS
    MUST(indexed_count<3500);
    method_addresses[indexed_count]=address;
#endif
    indexed_count++;
    Q fields[]={address,isa,parent,word(ro+8)};
    class_digest=mix(fw_string(class_digest,name),(const U *)fields,sizeof(fields));
    return 1;
}
static int index_image_classes(const char *path,W expected) {
    W id=buckets[slot(path)];
    MUST(id);
    const Image *im=images+id-1;
    W at=32,found=0;
    for(W i=0;i<word(im->header+16);i++) {
        MUST(im->length-at>=8);
        const U *cmd=im->header+at;
        W len=word(cmd+4);
        MUST(len>=8 && !(len&7) && len<=im->length-at);
        if(word(cmd)==25) {
            MUST(len>=72 && len==72+80ULL*word(cmd+64));
            for(W j=72;j<len;j+=80) {
                const U *s=cmd+j;
                if(!dsc_same(s,(const U *)"__objc_classlist",16)) continue;
                Q start=wide(cmd+24),size=wide(cmd+32),addr=wide(s+32),n=wide(s+40);
                MUST(!found && n==8ULL*expected && addr>=start && n<=size && addr-start<=size-n);
                const U *list=view_at(addr,n);
                MUST(list);
                for(W k=0;k<expected;k++) MUST(index_one_class(class_target(list+8*k)));
                found++;
            }
        }
        at+=len;
    }
    MUST(at==im->length && found==1);
    return 1;
}
int lab_index_classes(void) {
    class_digest=FNV_SEED;
    MUST(!indexed_count && index_image_classes("/usr/lib/libobjc.A.dylib",5));
    MUST(index_image_classes("/usr/lib/system/libxpc.dylib",36));
    MUST(index_image_classes("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation",141));
    W before=indexed_count;
    MUST(index_image_classes(roots[0],2723));
    spring_count=indexed_count-before;
    CacheClass *sb=class_slot("SBIconController"),*base=class_slot("NSObject");
    MUST(sb && sb->name && base && base->name && sb->parent==base->address);
    MUST(class_slot("OS_xpc_object")->name && class_slot("NSTaggedPointerString")->name);
    MUST(!class_slot("LabImmediate")->name);
    return 1;
}
static void class_report(void) {
    say("LIBKERNEL class index "); say_number(indexed_count);
    say(" names, "); say_number(spring_count);
    say(" SpringBoard, digest "); say_number(class_digest); say("\n");
}
