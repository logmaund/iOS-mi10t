#pragma once
#include "channel.h"

// One implementation for both providers. Only the computation and name
// differ. The existing Mach registry handshake happens after exec.
static int serve_dictionary(void) {
#ifdef XPC_SERVICE
    Body registration={.name=SERVICE_NAME,.serial=1};
#else
    Body registration={.name=SCALE_NAME,.serial=1};
#endif
    Port reply=reply_port(),directory=0,server=allocate_port();
    if(!reply || !server || bootstrap(reply,&directory,0)) return 160;
    Response published;
    if(call(directory,reply,PUBLISH,registration,server,&published) ||
       published.right || published.body.code!=OK || drop_send(directory)) return 161;
    unsigned calls=0;
    for(;;) {
        Envelope in;
        Dict out;
        reset_dict(&out);
#ifdef LAB_XPC_DATA
        if(!accept_data_or_dict(server,&in)) return 162;
#else
        if(!accept_dict(server,&in)) return 162;
#endif
        if(in.dict.count==1 && is_text(&in.dict,"op","stop")) {
            if(!put_bool(&out,"ok",1) || !put_number(&out,"calls",calls) ||
               !respond(&in,&out,0) || drop_receive(server)) return 163;
            return 0;
        }
        uint64_t value,tag;
        Slice blob;
        if(!job_fields(&in.dict,&value,&tag,&blob) || !is_text(&in.dict,"name",registration.name)) {
            if(!put_bool(&out,"ok",0) || !put_text(&out,"error","bad job") ||
               !respond(&in,&out,0)) return 164;
            continue;
        }
#ifdef XPC_SERVICE
        uint64_t result=[BoltChild probe:(int)value];
#else
        uint64_t result=2*value;
#endif
        if(!put_bool(&out,"ok",1) || !put_number(&out,"result",result) ||
           !put_number(&out,"tag",tag) || !put_data(&out,"blob",blob.data,blob.len) ||
           !put_number(&out,"pid",my_pid()) || !put_number(&out,"calls",++calls) ||
           !respond(&in,&out,0)) return 165;
    }
}
