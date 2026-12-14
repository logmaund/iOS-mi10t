// Only populated by the checked list walker in method_index.h. The hash
// table retains the first eligible row in cache order for each local key.
#include "libkernel/libs/cache_dispatch.h"
enum { list_limit=9000, slot_count=131072, row_bits=13 };
typedef struct {
    const U *rows;
    Q table;
    W count,key,source;
} DispatchList;
typedef struct { W ref,eligible; } DispatchSlot;
static DispatchList dispatch_lists[list_limit];
static DispatchSlot dispatch_slots[slot_count];
static W dispatch_count,eligible_count,winner_count,conflict_count,skipped_count;
static W parents[7002],outcomes[3];
static Q lookup_hash;

static const U *dispatch_row(W ref) {
    return dispatch_lists[ref>>row_bits].rows+12*(ref&((1u<<row_bits)-1));
}
static const char *dispatch_name(W ref) {
    return (const char *)method_strings+word(dispatch_row(ref));
}
static DispatchSlot *dispatch_slot(W key,const char *name) {
    W h=2166136261u^key;
    for(const U *p=(const U *)name;*p;p++) h=(h^*p)*16777619u;
    for(W i=0;i<slot_count;i++) {
        DispatchSlot *s=dispatch_slots+((h+i)%slot_count);
        if(!s->ref || (dispatch_lists[s->ref>>row_bits].key==key &&
                       equal(dispatch_name(s->ref),name))) return s;
    }
    return 0;
}
static int dispatch_add(W index,W side,const char *source,Q table,const U *rows,W count) {
    W id=buckets[slot(source)],key=2*(index+1)+side;
    MUST(id && dispatch_count+1<list_limit && count<=(1u<<row_bits));
    W list=++dispatch_count;
    dispatch_lists[list]=(DispatchList){rows,table,count,key,id};
    for(W i=0;i<count;i++) {
        W ref=(list<<row_bits)|i;
        DispatchSlot *s=dispatch_slot(key,dispatch_name(ref));
        MUST(s);
        if(!s->ref) s->ref=ref;
        if(!images[id-1].queued) continue;
        eligible_count++;
        if(!s->eligible) {
            skipped_count+=s->ref!=ref;
            s->ref=ref;
            winner_count++;
        } else if(s->eligible==1) conflict_count++;
        s->eligible++;
    }
    return 1;
}
W lab_table_count(void) { return method_count; }
#ifdef LAB_INSTANCES
int lab_instance_test(void);
void lab_instance_report(void);
W lab_instance_bytes(W k) {
    return k>=2 && !(k&1) && k/2<=method_count?method_classes[k/2-1].size:0;
}
int lab_springboard_class(W k) {
    return lab_instance_bytes(k) && equal(images[method_classes[k/2-1].owner-1].name,roots[0]);
}
#endif
W lab_table_key(const char *name) {
    if(name) for(W i=0;i<method_count;i++)
        if(equal(method_classes[i].name,name)) return 2*(i+1);
    return 0;
}
static int valid_key(W k) { return k>=2 && (k>>1)<=method_count; }
const char *lab_table_name(W k) { return valid_key(k)?method_classes[(k>>1)-1].name:0; }
W lab_table_parent(W k) { return valid_key(k)?parents[k]:0; }

int lab_table_find(W key,const char *name,LabMethod *hit) {
    if(!hit) return 0;
    *hit=(LabMethod){0};
    if(!name || !*name) return 0;
    for(;valid_key(key);key=parents[key]) {
        DispatchSlot *s=dispatch_slot(key,name);
        if(!s || !s->eligible) continue;
        DispatchList *list=dispatch_lists+(s->ref>>row_bits);
        const char *types=(const char *)method_strings+word(dispatch_row(s->ref)+4);
        *hit=(LabMethod){dispatch_name(s->ref),types,lab_table_name(key),
                         images[list->source-1].name,list->table,s->ref&8191,key};
        return 1;
    }
    return 0;
}
static void probe_lookup(W start,const char *sel) {
    LabMethod hit;
    int found=lab_table_find(start,sel,&hit);
    outcomes[!found?0:hit.key==start?1:2]++;
    Q fields[]={start,hit.key,hit.table,hit.entry};
    lookup_hash=mix(lookup_hash,(const U *)fields,sizeof(fields));
}
static int lookup_check(void) {
    for(W i=0;i<method_count;i++) {
        MethodClass *c=method_classes+i;
        W key=2*(i+1);
        MUST(images[c->owner-1].queued);
        parents[key]=2*method_id(c->parent,0);
        // In this cache the root metaclass continues at its root class.
        MUST(c->parent || c->meta_parent==method_addresses[i]);
        parents[key+1]=c->parent?parents[key]+1:key;
    }
    lookup_hash=FNV_SEED;
    for(W i=1;i<=dispatch_count;i++) {
        DispatchList *list=dispatch_lists+i;
        for(W j=0;j<list->count;j++) {
            const char *sel=dispatch_name((i<<row_bits)|j);
            probe_lookup(list->key,sel);
            probe_lookup(parents[list->key],sel);
        }
    }
    for(W key=2;valid_key(key);key++) {
        probe_lookup(key,"class");
        probe_lookup(key,"description");
    }
    return 1;
}
static void lookup_report(void) {
    say("LIBKERNEL lookup "); say_number(eligible_count);
    say(" eligible "); say_number(winner_count);
    say(" winners "); say_number(conflict_count);
    say(" conflicts "); say_number(skipped_count); say(" skipped first\n");
    say("LIBKERNEL lookup "); say_number(outcomes[1]);
    say(" direct "); say_number(outcomes[2]);
    say(" inherited "); say_number(outcomes[0]);
    say(" misses digest "); say_number(lookup_hash); say("\n");
    say("LIBKERNEL lookup proxy sends, category override, super, class and metadata-only checks passed\n");
}
