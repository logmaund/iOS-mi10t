// 24A446 only. Follow cache coordinates through bounded views. Never call
// an implementation pointer or modify the mapped class records.
typedef struct {
    Q isa,parent,meta_parent,methods[2];
    const char *name;
    W owner,size;
} MethodClass;
static MethodClass method_classes[3500];
static W address_table[8192],method_count,first_boundary,max_depth,owner_count;
static U external_owner[IMAGES];
static const char *method_sources[IMAGES];
static const U *method_strings;
static W source_count,selector_end,types_start,types_end;
static Q ancestry_hash,method_hash;
static W group_count,list_count,empty_count,entry_counts[2],spring_methods;

// Return a one-based entry number, or zero if this address is not indexed.
static W method_id(Q addr,int insert) {
    W pos=(addr>>3)&8191;
    while(address_table[pos]) {
        W id=address_table[pos];
        if(method_addresses[id-1]==addr) return id;
        pos=(pos+1)&8191;
    }
    if(!insert || method_count>=3500) return 0;
    method_addresses[method_count]=addr;
    return address_table[pos]=++method_count;
}

#ifdef LAB_LOOKUP
#include "cache_lookup.h"
#endif

static int collect_parents(void) {
    for(W i=0;i<indexed_count;i++) MUST(method_id(method_addresses[i],1)==i+1);
    // Appending unseen parents after the seeds keeps direct parents ahead
    // of ancestors and gives a deterministic breadth-first traversal.
    for(W i=0;i<method_count;i++) {
        Q addr=method_addresses[i];
        const U *obj=view_at(addr,40);
        MUST(obj && !(addr&7));
        MethodClass *c=method_classes+i;
        c->isa=class_target(obj);
        c->parent=class_target(obj+8);
        const U *meta=view_at(c->isa,40);
        MUST(meta && !(c->isa&7));
        c->meta_parent=class_target(meta+8);
        const U *ro=class_info(obj,0),*mr=class_info(meta,1);
        MUST(ro && mr && class_target(ro+24)==class_target(mr+24));
        const U *name=view_at(class_target(ro+24),128);
        MUST(name && *name);
        c->name=str_at(name,128,0);
        MUST(c->name);
        c->size=word(ro+8);
        const U *a=view_at(class_target(obj+32)&~7ULL,40);
        const U *b=view_at(class_target(meta+32)&~7ULL,40);
        MUST(a && b);
        c->methods[0]=class_target(a+32);
        c->methods[1]=class_target(b+32);
        if(c->parent) MUST(method_id(c->parent,1));
        if(i+1==indexed_count) first_boundary=method_count;
    }
    MUST(first_boundary==indexed_count+118);
    for(W i=0;i<method_count;i++) {
        W depth=0;
        MethodClass *c=method_classes+i;
        while(c->parent) {
            W id=method_id(c->parent,0);
            MUST(id && ++depth<method_count);
            MUST(method_classes[id-1].isa==c->meta_parent);
            c=method_classes+id-1;
        }
        if(depth>max_depth) max_depth=depth;
    }
    return 1;
}

static int method_owners(void) {
    // Identify definitions from actual class-list membership, even when
    // the parent belongs to a framework outside the initial four images.
    for(W i=0;i<IMAGES;i++) {
        const Image *im=images+i;
        W at=32,found=0;
        for(W j=0;j<word(im->header+16);j++) {
            MUST(im->length-at>=8);
            const U *cmd=im->header+at;
            W len=word(cmd+4);
            MUST(len>=8 && !(len&7) && len<=im->length-at);
            if(word(cmd)==25) {
                MUST(len>=72 && len==72+80ULL*word(cmd+64));
                for(W k=72;k<len;k+=80) {
                    const U *s=cmd+k;
                    if(!dsc_same(s,(const U *)"__objc_classlist",16)) continue;
                    Q start=wide(cmd+24),size=wide(cmd+32),addr=wide(s+32),n=wide(s+40);
                    MUST(!found++ && n && !(n&7) && n<=32768*8 && addr>=start &&
                         n<=size && addr-start<=size-n);
                    const U *list=view_at(addr,n);
                    MUST(list);
                    for(W off=0;off<n;off+=8) {
                        W id=method_id(class_target(list+off),0);
                        if(!id) continue;
                        MUST(!method_classes[id-1].owner);
                        method_classes[id-1].owner=i+1;
                        if(id>indexed_count && !external_owner[i]) {
                            external_owner[i]=1;
                            owner_count++;
                        }
                    }
                }
            }
            at+=len;
        }
        MUST(at==im->length);
    }
    return 1;
}

static int method_buffers(void) {
    Q off=wide(index_data+464);
    MUST(off<span && wide(index_data+472)>=96);
    const U *opt=view_at(lowest+off,96);
    MUST(opt && word(opt)==4);
    Q base=wide(opt+48),end=wide(opt+88),info=wide(opt+8);
    MUST(info<span && base<span && wide(opt+72) && wide(opt+72)<wide(opt+80) &&
         wide(opt+80)<end && end<=128*1024*1024);
    selector_end=wide(opt+72);
    types_start=wide(opt+80);
    types_end=end;
    method_strings=view_at(lowest+base,end);
    const U *header=view_at(lowest+info,8);
    MUST(method_strings && header && word(header+4)==24);
    source_count=word(header);
    MUST(source_count && source_count<=IMAGES);
    const U *entries=view_at(lowest+info+8,24ULL*source_count);
    MUST(entries);
    for(W i=0;i<source_count;i++) {
        Q addr=lowest+info+8+24*i+wide(entries+24*i);
        for(W j=0;j<IMAGES;j++) if(images[j].base==addr) {
            method_sources[i]=images[j].name;
            break;
        }
        MUST(method_sources[i]);
    }
    return 1;
}
static int hash_text(W off,W start,W end) {
    MUST(off>=start && off<end && (!off || !method_strings[off-1]));
    W available=end-off;
    const char *s=str_at(method_strings+off,available<1024?available:1024,0);
    MUST(s && *s);
    method_hash=fw_string(method_hash,s);
    return 1;
}

static int one_method_list(W index,W side,Q table,W image) {
    MethodClass *c=method_classes+index;
    const char *owner=images[c->owner-1].name;
    const char *source=image==0xffffffffu?owner:method_sources[image];
    const U *h=view_at(table,8);
    MUST(h && !(table&3));
    W count=word(h+4);
    MUST((!count && word(h)==3) || (count && count<=8192 && word(h)==0xe000000f));
    list_count++;
    entry_counts[side]+=count;
    if(equal(owner,roots[0])) spring_methods+=count;
    Q fields[]={method_addresses[index],side,table,image,count};
    method_hash=fw_string(mix(method_hash,(const U *)fields,sizeof(fields)),source);
    if(!count) { empty_count++; return 1; }
    const U *rows=view_at(table+8,12ULL*count);
    MUST(rows);
    for(W i=0;i<count;i++) {
        const U *entry=rows+12*i;
        MUST(hash_text(word(entry),0,selector_end));
        MUST(hash_text(word(entry+4),types_start,types_end));
        int32_t delta=(int32_t)word(entry+8);
        Q target=table+16+12*i+delta;
        MUST(delta && !(target&3) && view_at(target,4));
        method_hash=mix(method_hash,(const U *)&target,sizeof(target));
    }
#ifdef LAB_LOOKUP
    MUST(dispatch_add(index,side,source,table,rows,count));
#endif
    return 1;
}

static int index_methods(void) {
    MUST(collect_parents() && method_owners() && method_buffers());
    method_hash=ancestry_hash=FNV_SEED;
    for(W i=0;i<method_count;i++) {
        MethodClass *c=method_classes+i;
        MUST(c->owner);
        ancestry_hash=fw_string(fw_string(ancestry_hash,c->name),images[c->owner-1].name);
        Q fields[]={method_addresses[i],c->isa,c->parent,c->size};
        ancestry_hash=mix(ancestry_hash,(const U *)fields,sizeof(fields));
        for(W side=0;side<2;side++) {
            Q addr=c->methods[side];
            if(!addr) continue;
            MUST(!(addr&2));
            if(!(addr&1)) {
                MUST(one_method_list(i,side,addr,0xffffffffu));
                continue;
            }
            group_count++;
            const U *h=view_at(--addr,8);
            MUST(h && word(h)==8 && word(h+4) && word(h+4)<=4096);
            W n=word(h+4);
            const U *list=view_at(addr+8,8ULL*n);
            MUST(list);
            for(W j=0;j<n;j++) {
                Q v=wide(list+8*j);
                W image=v&65535;
                int64_t delta=(int64_t)v>>16;
                MUST(image<source_count && delta && !(delta&3));
                MUST(one_method_list(i,side,addr+8+8*j+delta,image));
            }
        }
    }
    return 1;
}
static void method_report(void) {
    say("LIBKERNEL parents "); say_number(first_boundary-indexed_count);
    say(" direct "); say_number(method_count-first_boundary);
    say(" transitive "); say_number(owner_count);
    say(" images "); say_number(method_count);
    say(" classes depth "); say_number(max_depth);
    say(" digest "); say_number(ancestry_hash); say("\n");
    say("LIBKERNEL methods "); say_number(group_count);
    say(" groups "); say_number(list_count); say(" lists "); say_number(empty_count); say(" empty\n");
    say("LIBKERNEL methods "); say_number(entry_counts[0]);
    say(" instance "); say_number(entry_counts[1]); say(" class "); say_number(spring_methods);
    say(" SpringBoard digest "); say_number(method_hash); say("\n");
}
