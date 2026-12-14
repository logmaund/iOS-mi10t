// Strict UTF-8 for length-delimited strings without embedded NULs.
#pragma once
#include <stdint.h>
static int xv_utf8(const uint8_t *s,unsigned n) {
    for(unsigned i=0;i<n;) {
        unsigned c=s[i++];
        if(!c) return 0;
        if(c<128) continue;
        if(c<194 || c>244) return 0;
        unsigned extra=c<224?1:c<240?2:3;
        if(n-i<extra) return 0;
        if((c==224 && s[i]<160) || (c==237 && s[i]>=160) ||
           (c==240 && s[i]<144) || (c==244 && s[i]>=144)) return 0;
        while(extra--) if((s[i++]&192)!=128) return 0;
    }
    return 1;
}
