// Two verified slices of the read-only UIKit image. Never execute a cache
// address or write to it. Only the one isolated slot can hold a result.
extern const unsigned char *lab_colour_slice(unsigned);
typedef struct { LabExtendedSRGB *fill,*stroke; } ColourBindings;
typedef struct {
    uint64_t address;
    LabExtendedSRGB *owner;
    ColourBindings bindings;
} ColourStorage;
static ColourStorage colour_store;

static uint64_t colour_page(uint64_t pc,uint32_t word) {
    int64_t pages=((word>>29)&3)|(((word>>5)&0x7ffff)<<2);
    if(pages>=0x100000) pages-=0x200000;
    return (pc&~4095ULL)+pages*4096;
}

// Continue with the name returned by the existing +initialize probe.
// Independently check the drawing reader, starting at its ADRP with the
// drawing context in x21. No path from class startup to drawing is assumed.
static bool colour_access(ColourStorage *slot,const void *name,bool drawing) {
    const unsigned char *bytes=lab_colour_slice(drawing);
    if(!bytes || !slot || (!drawing && slot->owner) ||
       (drawing && (!slot->owner || slot->bindings.fill || slot->bindings.stroke))) return false;
    const uint64_t start=drawing?0x1849171e4ULL:0x1848d92a4ULL;
    uintptr_t r[32]={0};
    if(drawing) r[21]=(uintptr_t)&slot->bindings;
    else r[0]=(uintptr_t)name;
    LabExtendedSRGB *created=NULL;
    ColourBindings pending={0};
    for(unsigned i=0;i<(drawing?8:3);i++) {
        uint32_t w;
        memcpy(&w,bytes+i*4,4);
        uint64_t pc=start+i*4;
        unsigned rd=w&31,rn=(w>>5)&31;
        if((w&0x9f000000)==0x90000000) {
            r[rd]=colour_page(pc,w);
        } else if((w&0xffc00000)==0xf9400000 || (w&0xffc00000)==0xf9000000) {
            uint64_t address=r[rn]+8*((w>>10)&4095);
            if(address!=slot->address) goto fail;
            if(w&0x00400000) {
                if(!drawing) goto fail;
                r[rd]=(uintptr_t)slot->owner;
            } else {
                if(drawing || !created || r[rd]!=(uintptr_t)created || i!=2) goto fail;
                slot->owner=created; // STR consumes the original Create reference.
                return true;
            }
        } else if((w&0xffe0ffe0)==0xaa0003e0) {
            r[rd]=r[(w>>16)&31];
        } else if((w>>26)==0x25) {
            // Import stubs and their exported symbols are checked by the
            // host. Only these three exact outgoing calls have local models.
            uint64_t target=pc+4ULL*(w&0x03ffffff);
            if(!drawing && target==0x18814e270ULL && !created) {
                created=lab_create_extended_srgb((const void *)r[0]);
                if(!created) goto fail;
                r[0]=(uintptr_t)created;
            } else {
                if(!drawing || r[0]!=(uintptr_t)&slot->bindings ||
                   r[1]!=(uintptr_t)slot->owner) goto fail;
                LabExtendedSRGB *arg=(LabExtendedSRGB *)r[1];
                if(target==0x18815a120ULL && !pending.fill) pending.fill=colour_retain(arg);
                else if(target==0x18815a180ULL && pending.fill && !pending.stroke)
                    pending.stroke=colour_retain(arg);
                else goto fail;
                r[0]=r[1]=0; // Require the next argument moves independently.
            }
        } else goto fail;
    }
    if(drawing && pending.fill && pending.stroke) {
        slot->bindings=pending;
        return true;
    }
fail:
    colour_release(pending.fill);
    colour_release(pending.stroke);
    colour_release(created);
    return false;
}

static int colour_handoff(const void *operand) {
    ColourStorage *s=&colour_store;
    REQUIRE(!s->owner && !s->bindings.fill && !s->bindings.stroke && !colour_disposals);
    s->address=0x1e4062740ULL;
    REQUIRE(!colour_access(s,NULL,true) && !colour_access(s,NULL,false) &&
            !colour_access(s,lab_hash_receiver,false) && !s->owner);
    REQUIRE(colour_access(s,operand,false));
    LabExtendedSRGB *value=s->owner;
    REQUIRE(value && value->name==operand && value->references==1);
    REQUIRE(!colour_access(s,operand,false) && s->owner==value);
    // A different address must not silently alias the initialized slot.
    ColourStorage unrelated={.address=s->address+8,.owner=value};
    REQUIRE(!colour_access(&unrelated,NULL,true) && !unrelated.bindings.fill &&
            !unrelated.bindings.stroke && value->references==1);
    REQUIRE(colour_access(s,NULL,true));
    REQUIRE(s->bindings.fill==value && s->bindings.stroke==value && value->references==3);
    REQUIRE(!colour_access(s,NULL,true) && value->references==3 && !colour_disposals);
    return 1;
}
static int colour_finish(void) {
    ColourStorage *s=&colour_store;
    LabExtendedSRGB *owner=s->owner;
    REQUIRE(owner && owner->references==3);
    s->owner=NULL;
    colour_release(owner);
    REQUIRE(!colour_disposals && s->bindings.fill->references==2 && colour_vectors(s->bindings.fill));
    colour_release(s->bindings.fill);
    s->bindings.fill=NULL;
    REQUIRE(!colour_disposals && s->bindings.stroke->references==1 && colour_vectors(s->bindings.stroke));
    colour_release(s->bindings.stroke);
    s->bindings.stroke=NULL;
    return colour_disposals==1 && !colour_access(s,NULL,true);
}
