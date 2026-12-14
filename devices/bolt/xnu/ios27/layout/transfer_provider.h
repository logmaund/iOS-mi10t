// Send two independent send-once rights alongside the same fileport.
// All reads after the first open are through transferred descriptors.
static int xt_callback(const Envelope *invitation,Port ack) {
    Port inbox=allocate_port(),peer=0,file=0,answers[2];
    unsigned pid;
    if(!inbox || !invitation->port || invitation->dict.count ||
       !xe_connect(invitation->port,inbox,&peer,&pid) || pid==my_pid() ||
       drop_send(invitation->port)) return 0;
    long fd=syscall6(SYS_open,(long)"/sbin/launchd",0,0,0,0,0);
    if(fd<0 || syscall6(xt_makeport,fd,(long)&file,0,0,0,0) ||
       syscall6(SYS_close,fd,0,0,0,0,0)) return 0;
    Packet p;
    Dict d;
    reset_dict(&d);
    if(!put_text(&d,"key","file")) return 0;
    for(unsigned i=0;i<2;i++) {
        answers[i]=allocate_port();
        if(!answers[i]) return 0;
        encode_dict(&p,(Header){COPY_SEND|(MAKE_ONCE<<8),0,peer,answers[i],0,xt_request},
                    &d,i+1,file);
        if(message(&p.buf,SEND|QUEUE_CALL,0)) return 0;
    }
    if(drop_send(file)) return 0;
    reset_dict(&d);
    encode_dict(&p,(Header){COPY_SEND,0,peer,0,0,xt_shutdown},&d,3,0);
    if(message(&p.buf,SEND|QUEUE_CALL,0)) return 0;
    for(unsigned i=0;i<2;i++) {
        if(message(&p.buf,0,answers[i])) return 0;
        Header h=p.buf.h;
        if(h.local!=answers[i] || h.remote || h.voucher) return 0;
        if(i) {
            if(h.id!=SEND_ONCE_NOTE || (h.bits&COMPLEX) || h.size!=sizeof(Header)) return 0;
        } else {
            Envelope e;
            if(h.id!=xt_response || !decode_dict(&p,&e) || !e.port || e.serial!=1 ||
               e.dict.count!=1 || !is_text(&e.dict,"key","file")) return 0;
            fd=syscall6(xt_makefd,e.port,0,0,0,0,0);
            if(fd<0 || drop_send(e.port)) return 0;
            // Compare the next bytes with an independently opened copy.
            uint8_t tail[16],reference[24];
            long ref=syscall6(SYS_open,(long)"/sbin/launchd",0,0,0,0,0);
            if(ref<0 || syscall6(SYS_read,ref,(long)reference,24,0,0,0)!=24 ||
               syscall6(SYS_read,fd,(long)tail,16,0,0,0)!=16 ||
               !equal_bytes(reference+8,tail,16) || syscall6(SYS_close,ref,0,0,0,0,0) ||
               syscall6(SYS_close,fd,0,0,0,0,0)) return 0;
        }
        if(drop_receive(answers[i])) return 0;
    }
    if(drop_send(peer) || drop_receive(inbox)) return 0;
    Envelope response={.serial=invitation->serial,.port=ack};
    return put_number(&d,"pid",my_pid()) && put_number(&d,"offset",8) &&
           put_bool(&d,"abandoned",1) && respond(&response,&d,0);
}
