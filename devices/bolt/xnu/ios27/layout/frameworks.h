// Compare external names only. No binding, calls or writes to cache pages.
typedef struct {
    Q vm,file,span;
    W symbols,total,strings,length,first,count;
    W exports,bytes;
} FrameworkTable;

static int fw_table(const U *h,W end,int local,FrameworkTable *t,struct library *deps) {
    W at=32,sym=0,dyn=0,link=0,trie=0;
    MUST(end>=32 && word(h)==0xfeedfacf && word(h+4)==0x100000c &&
         word(h+12)==(local?7u:6u) && word(h+20)==end-32);
    for(W i=0;i<word(h+16);i++) {
        MUST(end-at>=8);
        const U *p=h+at;
        W cmd=word(p),len=word(p+4);
        MUST(len>=8 && len<=end-at && !(len%8));
        if(cmd==2) {
            MUST(len==24 && !sym++);
            t->symbols=word(p+8); t->total=word(p+12);
            t->strings=word(p+16); t->length=word(p+20);
        } else if(cmd==11) {
            MUST(len==80 && !dyn++);
            t->first=word(p+(local?16:24)); t->count=word(p+(local?20:28));
        } else if(cmd==25 && len>=72 && dsc_same(p+8,(const U *)"__LINKEDIT",11)) {
            MUST(!link++);
            t->vm=wide(p+24); t->file=wide(p+40); t->span=wide(p+48);
        } else if(cmd==0x80000033) {
            MUST(len==16 && !trie++);
            t->exports=word(p+8); t->bytes=word(p+12);
        } else if(deps && (cmd==12 || cmd==0x80000018 || cmd==0x8000001f || cmd==0x80000023)) {
            MUST(len>=24 && word(p+8)>=24 && deps->count<48);
            const char *path=str_at(p,len,word(p+8));
            MUST(path);
            int id=find_lib(path);
            MUST(id && !failure);
            deps->dep[deps->count]=id;
            deps->mode[deps->count++]=cmd;
        }
        at+=len;
    }
    MUST(at==end && link && t->span && t->vm+t->span>t->vm);
    if(!local && !deps) { MUST(trie); return 1; }
    MUST(sym && dyn && t->count && t->first<=t->total && t->count<=t->total-t->first);
    MUST(t->symbols>=t->file && t->symbols-t->file<=t->span &&
         16ULL*t->total<=t->span-(t->symbols-t->file));
    MUST(t->strings>=t->file && t->length && t->length<=t->span &&
         t->strings-t->file<=t->span-t->length);
    return 1;
}

// Read this project's interpreter on the guest root, separate from /mnt.
// Keep the strings alive while later image checks reuse the fixup workspace.
// The two migration interpreters have more than 32 KiB of symbol strings.
// Keep explicit bounds for both tables and the shared nlist scratch space.
static U fw_strings[65536];
static const char *fw_names[4096];
static W fw_count;
static int fw_local(void) {
    FrameworkTable t;
    const char *path="/usr/lib/dyld";
    MUST(fetch(path,0,head,sizeof(head)) && word(head+20)<=sizeof(head)-32);
    MUST(fw_table(head,32+word(head+20),1,&t,0) && t.count<=sizeof(fw_names)/sizeof(*fw_names));
    MUST(t.length<=sizeof(fw_strings) && fetch(path,t.strings,fw_strings,t.length));
    // Read nlist_64 chunks. The button workload exceeds one scratch buffer.
    const W capacity=sizeof(fixups)/16;
    for(W base=0;base<t.count;) {
        W count=t.count-base;
        if(count>capacity) count=capacity;
        MUST(count && fetch(path,t.symbols+16ULL*(t.first+base),fixups,count*16));
        for(W i=0;i<count;i++) {
            const U *p=fixups+i*16;
            MUST((p[4]&0xe1)==1 && (p[4]&14));
            const char *s=str_at(fw_strings,t.length,word(p));
            MUST(s && *s);
            fw_names[base+i]=s;
        }
        base+=count;
    }
    fw_count=t.count;
    return 1;
}

// The earlier libSystem walk already contains the reexport graph. Three
// additional CF providers supply direct definitions in this pinned image.
static int fw_exports(struct library *lib) {
    if(lib->exports) return 1;
    W id=buckets[slot(lib->name)];
    MUST(id);
    const Image *im=images+id-1;
    FrameworkTable t;
    MUST(system_identity(im,lib->name) && fw_table(im->header,im->length,0,&t,0));
    MUST(t.bytes && t.bytes<=t.span && t.exports>=t.file && t.exports-t.file<=t.span-t.bytes);
    lib->exports=view_at(t.vm+(t.exports-t.file),t.bytes);
    lib->size=t.bytes;
    MUST(lib->exports);
    return 1;
}

static Q fw_string(Q h,const char *s) {
    do { h=(h^(U)*s)*1099511628211ULL; } while(*s++);
    return h;
}

static int fw_probe(const char *path,const char *label) {
    W id=buckets[slot(path)];
    MUST(id);
    const Image *im=images+id-1;
    FrameworkTable t;
    struct library deps;
    deps.count=0;
    MUST(system_identity(im,path) && fw_table(im->header,im->length,0,&t,&deps));
    for(W i=0;i<deps.count;i++) MUST(fw_exports(libs+deps.dep[i]));
    init_images=init_count=objc_classes=objc_categories=0;
    init_hash=FNV_SEED;
    MUST(startup_sections(im->base,im->header,word(im->header+16)));
    MUST(t.count<=4096);
    const U *rows=view_at(t.vm+(t.symbols-t.file)+16ULL*t.first,16ULL*t.count);
    const U *strings=view_at(t.vm+(t.strings-t.file),t.length);
    MUST(rows && strings);
    Q routes_hash=FNV_SEED,names_hash=FNV_SEED;
    W weak=0,matches=0;
    for(W i=0;i<t.count;i++) {
        const U *p=rows+16*i;
        W ordinal=p[7],flags=p[6];
        MUST(p[4]==1 && !p[5] && !wide(p+8) && ordinal && ordinal<=deps.count &&
             (!flags || flags==64) && word(p));
        const char *symbol=str_at(strings,t.length,word(p));
        MUST(symbol && *symbol);
        if(flags) weak++;
        int declared=deps.dep[ordinal-1];
        W mode=deps.mode[ordinal-1];
        struct route r;
        int resolved=provider(declared,symbol,0,&r);
        MUST(resolved && !failure);
        Q h=fw_string(mix(routes_hash,p+6,2),symbol);
        h=fw_string(h,libs[declared].name);
        h=fw_string(h,mode==12?"load":mode==0x80000018?"weak":mode==0x8000001f?"reexport":"upward");
        for(W j=0;r.steps[j];j++) {
            h=mix(h,(const U *)r.steps+j,1);
            h=fw_string(h,libs[r.targets[j]].name);
        }
        routes_hash=fw_string(h,"");
        for(W j=0;j<fw_count;j++) if(equal(symbol,fw_names[j])) {
            names_hash=fw_string(names_hash,symbol);
            matches++;
            break;
        }
    }
    say("LIBKERNEL "); say(label); say(" deps "); say_number(deps.count);
    say(" imports "); say_number(t.count); say(" weak "); say_number(weak);
    say(" routes "); say_number(routes_hash); say("\n");
    say("LIBKERNEL "); say(label); say(" offsets "); say_number(init_count);
    say(" classes "); say_number(objc_classes); say(" categories "); say_number(objc_categories);
    say(" digest "); say_number(init_hash); say("\n");
    say("LIBKERNEL "); say(label); say(" interpreter names "); say_number(matches);
    say(" digest "); say_number(names_hash); say("\n");
    return 1;
}

static int framework_metadata(void) {
    return fw_local() && fw_probe("/usr/lib/system/libxpc.dylib","libxpc") &&
        fw_probe("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation","CoreFoundation");
}
