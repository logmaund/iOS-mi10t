// Consult the real cache index for each LC_LOAD_DYLIB of a known project
// image. A metadata hit never supplies a function or a data pointer.
static W cache_hits,project_edges;
static const Image *system_image;

static int system_identity(const Image *image,const char *name) {
    const U *h=image->header;
    W at=32,matched=0;
    if((Q)h!=destination(image->base,image->length) || word(h+12)!=6) return 0;
    for(W i=0;i<word(h+16);i++) {
        if(at>image->length-8) return 0;
        const U *cmd=h+at;
        W len=word(cmd+4);
        if(len<8 || len>image->length-at || len%8) return 0;
        if(word(cmd)==13) {
            if(len<24) return 0;
            const char *id=str_at(cmd,len,word(cmd+8));
            if(!id || !equal(id,name)) return 0;
            matched++;
        }
        at+=len;
    }
    return at==image->length && matched==1;
}

int layout_inputs(const U *h,unsigned cached,unsigned local) {
    if(!window || !h || word(h)!=0xfeedfacf || word(h+20)>PAGE_BYTES-32) return 0;
    W end=32+word(h+20),at=32,hits=0,files_seen=0;
    for(W i=0;i<word(h+16);i++) {
        if(at>end-8) return 0;
        const U *cmd=h+at;
        W len=word(cmd+4);
        if(len<8 || len>end-at || len%8) return 0;
        if(word(cmd)==12) {
            if(len<24 || word(cmd+8)<24) return 0;
            const char *name=str_at(cmd,len,word(cmd+8));
            if(!name) return 0;
            W id=buckets[slot(name)];
            if(id) {
                const Image *image=images+id-1;
                if(!equal(name,"/usr/lib/libSystem.B.dylib") ||
                   (system_image && image!=system_image) || !system_identity(image,name)) return 0;
                system_image=image;
                hits++;
            } else {
                if(!equal(name,"/usr/lib/libClasses.dylib") && !equal(name,"/usr/lib/libProbe.dylib") &&
                   !equal(name,"/usr/lib/libAlpha.dylib") && !equal(name,"/usr/lib/libBeta.dylib")) return 0;
                files_seen++;
            }
        }
        at+=len;
    }
    if(at!=end || hits!=cached || files_seen!=local) return 0;
    cache_hits+=hits;
    project_edges+=files_seen;
    return 1;
}
