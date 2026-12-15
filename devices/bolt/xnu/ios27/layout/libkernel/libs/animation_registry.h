// Read-only analysis of a Swift metatype registration. These are cache VAs
// for identity comparisons only. No Swift object, callable witness, or
// return register is synthesized. The private record dies before unmapping.
extern const unsigned char *lab_animation_range(uint64_t);
typedef struct {
    uint64_t registry,definition,conformance,protocol;
} AnimationEvidence;
static AnimationEvidence animation_binding;
static unsigned animation_stores;

static uint32_t animation_word(const unsigned char *bytes,unsigned i) {
    uint32_t word;
    memcpy(&word,bytes+4*i,4);
    return word;
}
static uint64_t animation_pair(uint64_t pc,const unsigned char *bytes,unsigned i,unsigned scale) {
    return colour_page(pc+4*i,animation_word(bytes,i))+
           scale*((animation_word(bytes,i+1)>>10)&4095);
}
static uint64_t animation_metadata(uint64_t accessor) {
    const unsigned char *code=lab_animation_range(accessor);
    if(!code || (accessor!=0x19f1e3c00ULL && accessor!=0x184903bc0ULL)) return 0;
    uint64_t type=animation_pair(accessor,code,3,1);
    return lab_animation_range(type)?type:0;
}

// Validate the actual Swift descriptor path, not a class-name match.
// The host also checks module names, import targets, and the indirect
// requirement references against the corresponding protocol descriptors.
static bool animation_valid(AnimationEvidence e) {
    const unsigned char *caller=lab_animation_range(0x18492df98ULL);
    const unsigned char *lookup=lab_animation_range(0x18492dfd8ULL);
    if(!caller || !lookup ||
       animation_word(caller,6)!=0xaa0003f4 || // registry self in x20
       animation_word(caller,8)!=0xaa0003f3 || // definition saved in x19
       animation_word(caller,10)!=0xaa0003e1 || // needs a real witness in x1
       animation_word(caller,11)!=0xaa1303e0 ||
       !e.registry || e.registry!=animation_metadata(0x19f1e3c00ULL) ||
       !e.definition || e.definition!=animation_metadata(0x184903bc0ULL) ||
       e.conformance!=animation_pair(0x18492dfd8ULL,lookup,9,1) ||
       e.protocol!=0x19f1edfdcULL) return false;
    const unsigned char *desc=lab_animation_range(e.conformance);
    const unsigned char *proto=lab_animation_range(e.protocol);
    if(!desc || !proto || animation_word(desc,4)!=3 || animation_word(proto,4)!=3) return false;
    uint64_t info=e.conformance+4+(int32_t)animation_word(desc,1);
    const unsigned char *metadata=lab_animation_range(info);
    return metadata && info==0x18665a03cULL &&
           info+12+(int32_t)animation_word(metadata,3)==0x184903bc0ULL;
}

// Conditional model of setDefinition's first-writer behavior only.
// Reject invalid evidence before modeling the setter. The Swift setter
// itself relies on its caller to provide a well-typed existential metatype.
static bool animation_record(AnimationEvidence evidence) {
    if(!animation_valid(evidence)) return false;
    const uint64_t pc=0x19f1e3b68ULL;
    const unsigned char *code=lab_animation_range(pc);
    if(!code || animation_word(code,2)!=0xb4000048 ||
       animation_word(code,3)!=0xd65f03c0 || animation_word(code,6)!=0xa9000500 ||
       animation_word(code,7)!=0xd65f03c0) return false;
    uint64_t slot=animation_pair(pc,code,0,8);
    if(slot!=animation_pair(pc,code,4,1) || !lab_animation_range(slot)) return false;
    if(!animation_binding.definition) {
        animation_binding=evidence;
        animation_stores++;
    }
    return true;
}

static int animation_probe(const ColourStorage *s) {
    REQUIRE(s->owner && s->owner==s->bindings.fill && s->owner==s->bindings.stroke);
    REQUIRE(!animation_stores && !animation_binding.definition);
    const unsigned char *lookup=lab_animation_range(0x18492dfd8ULL);
    REQUIRE(lookup && lab_animation_range(animation_pair(0x18492dfd8ULL,lookup,0,8)));
    AnimationEvidence e={animation_metadata(0x19f1e3c00ULL),animation_metadata(0x184903bc0ULL),
                         animation_pair(0x18492dfd8ULL,lookup,9,1),0x19f1edfdcULL};
    AnimationEvidence bad=e;
    bad.registry=e.definition;
    REQUIRE(!animation_record(bad));
    bad=e; bad.definition=e.registry;
    REQUIRE(!animation_record(bad));
    bad=e; bad.conformance=0;
    REQUIRE(!animation_record(bad));
    bad=e; bad.protocol=e.conformance;
    REQUIRE(!animation_record(bad) && !animation_stores && !animation_binding.definition);
    REQUIRE(animation_record(e) && animation_record(e) && !animation_record(bad));
    return animation_stores==1 && animation_binding.definition==e.definition &&
           animation_binding.registry==e.registry && animation_binding.conformance==e.conformance;
}
static int animation_finish(void) {
    // The association outlives the calling scope. Drop only test evidence.
    REQUIRE(animation_stores==1 && animation_valid(animation_binding));
    animation_binding=(AnimationEvidence){0};
    return !animation_valid(animation_binding) && !animation_binding.definition;
}
