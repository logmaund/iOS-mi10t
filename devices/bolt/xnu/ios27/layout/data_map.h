// Read-only Mach map RPC shared by the interpreter and the standalone provider.
#pragma once
#include "../mach/ports.h"
#pragma pack(push,4)
typedef struct {
    Header h; Right entry; uint8_t ndr[8];
    uint64_t hint,size,mask; uint32_t flags; uint64_t offset;
    uint32_t copy,current,maximum,inherit;
} DataMapRequest;
typedef struct { Header h; Scalar status; uint64_t address; } DataMapReply;
#pragma pack(pop)
_Static_assert(sizeof(DataMapRequest)==100 && sizeof(DataMapReply)==44,"map RPC");
static const uint8_t *data_map_entry(Port entry,size_t span) {
    Port reply=reply_port();
    if(!reply) return NULL;
    union { Buffer b; DataMapRequest req; DataMapReply res; } u;
    u.req=(DataMapRequest){
        .h={COMPLEX|COPY_SEND|(MAKE_ONCE<<8),sizeof(u.req),self_task(),reply,0,4811},
        .entry=transfer(entry,COPY_SEND),.ndr={[4]=1},.size=span,.flags=1,
        .current=1,.maximum=1,.inherit=2
    };
    int ok=!message(&u.b,SEND|KOBJECT_CALL,reply) &&
        u.b.h.id==4911 && u.b.h.local==reply && !u.b.h.remote && !(u.b.h.bits&COMPLEX) &&
        u.b.h.size==sizeof(u.res) && !u.res.status.value && u.res.address;
    if(drop_receive(reply) || !ok) return NULL;
    return (const uint8_t *)u.res.address;
}
