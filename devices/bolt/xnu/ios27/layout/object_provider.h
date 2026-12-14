// Independent requester. Each call has its own inbox. The third reply
// dictionary is deliberately discarded by the peer.
static int xo_callback(const Envelope *invitation,Port ack) {
    Port inbox=allocate_port(),peer=0,replies[3];
    unsigned pid;
    if(!inbox || !invitation->port || invitation->dict.count ||
       !xe_connect(invitation->port,inbox,&peer,&pid) || pid==my_pid() ||
       drop_send(invitation->port)) return 0;

    // Fixed vector encoded independently of the client object implementation.
    uint8_t bytes[]={XV_DICT,2,1,'i',XV_UINT,0,0,0,0,0,0,0,0,1,'v',XV_NULL};
    for(unsigned i=0;i<3;i++) {
        bytes[5]=i+1;
        Dict d;
        Packet p;
        reset_dict(&d);
        replies[i]=allocate_port();
        if(!replies[i] || !put_data(&d,"tree",bytes,sizeof(bytes))) return 0;
        encode_dict(&p,(Header){COPY_SEND|(MAKE_ONCE<<8),0,peer,replies[i],0,xo_request},&d,i+1,0);
        if(message(&p.buf,SEND|QUEUE_CALL,0)) return 0;
    }
    for(unsigned i=0;i<3;i++) {
        Packet p;
        if(message(&p.buf,0,replies[i])) return 0;
        Header h=p.buf.h;
        if(h.local!=replies[i] || h.remote || h.voucher || (h.bits&COMPLEX)) return 0;
        if(i==2) {
            if(h.id!=SEND_ONCE_NOTE || h.size!=sizeof(Header)) return 0;
        } else {
            Envelope e;
            Slice s;
            bytes[5]=i+1;
            if(h.id!=xo_response || !decode_dict(&p,&e) || e.serial!=i+1 ||
               e.dict.count!=1 || !get_field(&e.dict,"tree",DATA,&s) ||
               s.len!=sizeof(bytes) || !equal_bytes(s.data,bytes,s.len)) return 0;
        }
        if(drop_receive(replies[i])) return 0;
    }
    if(drop_send(peer) || drop_receive(inbox)) return 0;
    Dict out;
    reset_dict(&out);
    Envelope request={.serial=invitation->serial,.port=ack};
    return put_number(&out,"pid",my_pid()) && put_number(&out,"matched",2) &&
           put_bool(&out,"abandoned",1) && respond(&request,&out,0);
}
