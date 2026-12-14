// One in-flight offer per private service. Ordinary RPC calls keep their
// original packet and stop-count semantics.
#include "data_wire.h"
#ifdef LAB_VALUES
#define XV_PROVIDER
#include "value_wire.h"
#ifdef LAB_ENDPOINTS
#include "endpoint_wire.h"
#ifdef LAB_OBJECTS
#include "object_provider.h"
#ifdef LAB_TRANSFER
#include "transfer_provider.h"
#endif
#endif
#endif
#endif

static int read_offer(const Envelope *offer,uint64_t *sum,Slice *small) {
    const Dict *d=&offer->dict;
    uint64_t n,expected;
    if(!get_number(d,"n",&n) || n>data_max) return share_size;
    if(!get_number(d,"sum",&expected)) return share_shape;
    if(n<=data_inline) {
        if(offer->port || d->count!=3 || !get_field(d,"blob",DATA,small) ||
           small->len!=n) return share_shape;
        *sum=share_hash(small->data,n);
    } else {
        if(!offer->port || d->count!=2) return share_shape;
        size_t span=(n+data_page-1)&~(size_t)(data_page-1);
        const uint8_t *p=data_map_entry(offer->port,span);
        if(!p) return share_map;
        int valid=syscall6(74,(long)p,span,3,0,0,0)<0;
        *sum=share_hash(p,n);
        for(size_t i=n;i<span;i++) if(p[i]) valid=0;
        if(syscall6(73,(long)p,span,0,0,0,0)) finish(166);
        if(!valid) return share_map;
    }
    return *sum==expected?share_ok:share_checksum;
}

static int serve_offer(Port server,Port reply,const Envelope *offer) {
    // Wait for the sender's release before attempting any mapping or read.
    Packet packet;
    Envelope gate;
    if(message(&packet.buf,0,server)) return 0;
    Header h=packet.buf.h;
    if(h.local!=server || h.remote || h.voucher || h.id!=data_released ||
       (h.bits&COMPLEX) || !decode_dict(&packet,&gate) || gate.dict.count) return 0;
    Slice small={0};
    uint64_t sum=0;
    unsigned status=gate.serial==offer->serial?read_offer(offer,&sum,&small):share_serial;
    Dict out;
    reset_dict(&out);
    if(!put_number(&out,"status",status) || !put_number(&out,"pid",my_pid())) return 0;
    if(!status) {
        if(!put_number(&out,"sum",sum)) return 0;
        if(!offer->port && !put_data(&out,"blob",small.data,small.len)) return 0;
    } else if(offer->port && drop_send(offer->port)) return 0;

    // Move the service's only reference back to the caller on success.
    Port entry=status?0:offer->port;
    encode_dict(&packet,(Header){ONCE,0,reply,0,0,RESPONSE_ID},&out,offer->serial,entry);
    if(entry) packet.with_port.descriptor.disposition=SEND_RIGHT; // MACH_MSG_TYPE_MOVE_SEND
    return !message(&packet.buf,SEND|QUEUE_CALL,0);
}
static int accept_data_or_dict(Port server,Envelope *in) {
    for(;;) {
        Packet p;
        if(message(&p.buf,0,server)) return 0;
        Header h=p.buf.h;
        if(h.local!=server || !h.remote || h.voucher || (h.bits&31)!=ONCE ||
           !decode_dict(&p,in)) return 0;
#ifdef LAB_VALUES
#ifdef LAB_ENDPOINTS
#ifdef LAB_OBJECTS
#ifdef LAB_TRANSFER
        if(h.id==xt_invite) {
            if(!xt_callback(in,h.remote)) return 0;
            continue;
        }
#endif
        if(h.id==xo_invite) {
            if(!xo_callback(in,h.remote)) return 0;
            continue;
        }
#endif
        if(h.id==xe_invite) {
            if(!xe_callback(in,h.remote)) return 0;
            continue;
        }
#endif
        if(h.id==xv_request && !in->port) {
#ifdef LAB_ENDPOINTS
            // Only the extra provider exits with a reply still outstanding.
            if(xe_generation && ++xe_requests==2 && xe_generation==3) finish(0);
#endif
            if(!xv_serve(in,h.remote)) return 0;
            continue;
        }
#endif
        if(h.id==REQUEST_ID && !in->port) {
            in->port=h.remote;
            return 1;
        }
        if(h.id!=data_offer || !serve_offer(server,h.remote,in)) return 0;
    }
}
