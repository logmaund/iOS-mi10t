#pragma once
#include <stdint.h>
#include <string.h>

namespace bolt {
constexpr uint32_t page=4096, capacity=0x540000-page, sectors=32768;
constexpr uint16_t port=37651;
struct Header {
    uint8_t magic[8], nonce[16], digest[32];
    uint32_t length, first, last; // little-endian, EFI sector bounds inclusive
    uint8_t siglen, signature[72], reserved[3];
};
static_assert(sizeof(Header)==144 && __builtin_offsetof(Header,siglen)==68,"wire header");
static uint8_t buffer[page];
static bool valid(const Header &h, const uint8_t *challenge) {
    return !memcmp(h.magic,"BOLTUSB1",8) &&
        (!challenge || !memcmp(challenge,h.nonce,16)) &&
        h.length<=capacity && !(h.length%512) &&
        h.first && h.first<=h.last && h.last<h.length/512 &&
        h.siglen && h.siglen<=72 &&
        !memcmp(h.reserved,"\0\0\0",3) &&
        verifySignature((const uint8_t*)&h,68,h.signature,h.siglen);
}

template<class Flash>
bool mountedImage(Flash &f,Header &h) {
    return f.read(0,&h,sizeof h) && valid(h,nullptr) && f.check(h.length,h.digest);
}

// No update runs while USB is active. Duplicate payloads exercise the
// transport and compare every byte against flash without cycling its cells.
template<class Flash,class Stream>
bool receive(Flash &f,Stream &s,const uint8_t *challenge,const Header *current) {
    Header h{};
    if (!s.take(&h,sizeof h) || !valid(h,challenge)) return false;
    const bool duplicate=current && h.length==current->length &&
        !memcmp(h.digest,current->digest,32);
    if (!s.sendByte(duplicate?'C':'W')) return false;
    if (!duplicate && !f.erase(0)) return false;
    for (uint32_t i=0;i<h.length;i+=page) {
        const uint32_t n=h.length-i<page?h.length-i:page;
        if (!s.take(buffer,n)) return false;
        if (duplicate) {
            if (!f.compare(page+i,buffer,n)) return false;
        } else if (!f.erase(page+i) || !f.write(page+i,buffer,n)) return false;
    }
    if (!f.check(h.length,h.digest)) return false;
    if (!duplicate && !f.write(0,&h,sizeof h)) return false;
    Header checked{};
    return mountedImage(f,checked) && !memcmp(&checked,duplicate?current:&h,sizeof h);
}

template<class Flash>
int32_t diskRead(Flash &f,uint32_t used,uint32_t lba,uint32_t off,void *dst,uint32_t len) {
    const uint64_t pos=uint64_t(lba)*512+off;
    if (!used || used>capacity || pos+len>sectors*512ULL) return -1;
    uint32_t n=pos>=used?0:(pos+len>used?used-pos:len);
    if (n && !f.read(page+pos,dst,n)) return -1;
    if (n<len) memset((uint8_t*)dst+n,0,len-n);
    return len;
}
}
