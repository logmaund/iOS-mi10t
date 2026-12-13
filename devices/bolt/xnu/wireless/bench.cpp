// Mac loopback implementation of the ESP's flash, socket and crypto adapters.
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/x509.h>
#include <openssl/rand.h>
#include <cstdio>
#include <cassert>
#include <unistd.h>
#include <vector>
#include "pairing.h"

static bool verifySignature(const uint8_t *msg,size_t n,const uint8_t *sig,size_t size) {
    const unsigned char *p=publicKey;
    auto pk=d2i_PUBKEY(nullptr,&p,sizeof publicKey);
    auto ctx=EVP_MD_CTX_new();
    bool ok=pk && ctx && EVP_DigestVerifyInit(ctx,nullptr,EVP_sha256(),nullptr,pk)==1 &&
        EVP_DigestVerify(ctx,sig,size,msg,n)==1;
    EVP_MD_CTX_free(ctx);
    EVP_PKEY_free(pk);
    return ok;
}
#include "stage.h"

struct Flash {
    std::vector<uint8_t> mem=std::vector<uint8_t>(bolt::capacity+bolt::page,255);
    unsigned erases=0;
    bool erase(uint32_t pos) {
        assert(pos%bolt::page==0 && pos+bolt::page<=mem.size());
        memset(mem.data()+pos,255,bolt::page);
        erases++;
        return true;
    }
    bool read(uint32_t pos,void *buf,size_t n) {
        assert(pos+n<=mem.size());
        memcpy(buf,mem.data()+pos,n);
        return true;
    }
    bool compare(uint32_t pos,const void *buf,size_t n) {
        assert(pos+n<=mem.size());
        return !memcmp(buf,mem.data()+pos,n);
    }
    bool write(uint32_t pos,const void *buf,size_t n) {
        assert(pos+n<=mem.size());
        for (size_t i=pos;i<pos+n;i++) assert(mem[i]==255);
        memcpy(mem.data()+pos,buf,n);
        return true;
    }
    bool check(uint32_t n,const uint8_t *want) {
        uint8_t hash[32];
        return SHA256(mem.data()+bolt::page,n,hash) && !memcmp(hash,want,32);
    }
};

struct Link {
    uint8_t mode=0;
    bool take(void *dst,size_t n) {
        while (n) {
            auto r=read(0,dst,n);
            if (r<=0) return false;
            dst=(uint8_t*)dst+r;
            n-=r;
        }
        return true;
    }
    bool sendByte(uint8_t value) {
        mode=value;
        return write(1,&value,1)==1;
    }
    void tag(char kind,const uint8_t *request,const uint8_t *nonce,const uint8_t *digest) {
        uint8_t msg[66],out[32];
        msg[0]=kind;
        memcpy(msg+1,request,16);
        memcpy(msg+17,nonce,16);
        if (digest) {msg[33]=mode; memcpy(msg+34,digest,32);}
        assert(HMAC(EVP_sha256(),linkKey,sizeof linkKey,msg,digest?66:33,out,nullptr));
        assert(write(1,out,32)==32);
    }
};

int main(int argc,char **argv) {
    Flash f;
    if (argc>1) {
        FILE *in=fopen(argv[1],"rb");
        assert(in && fread(f.mem.data(),1,f.mem.size(),in)>bolt::page);
        fclose(in);
    }
    bolt::Header h{};
    bool before=bolt::mountedImage(f,h);
    uint8_t request[16],nonce[16];
    Link s;
    assert(s.take(request,16));
    assert(RAND_bytes(nonce,16)==1 && write(1,nonce,16)==16);
    s.tag('H',request,nonce,nullptr);
    bool ok=bolt::receive(f,s,nonce,before?&h:nullptr);
    bool after=bolt::mountedImage(f,h);
    fprintf(stderr,"%d %d %d %u\n",before,ok,after,f.erases);
    if (!ok) return 0;
    assert(after);
    s.tag('R',request,nonce,h.digest);
    FILE *out=fopen("esp/readback.img","wb");
    assert(out);
    uint8_t block[4096];
    for (uint32_t i=0;i<bolt::sectors;i+=8) {
        assert(bolt::diskRead(f,h.length,i,0,block,sizeof block)==sizeof block);
        assert(fwrite(block,1,sizeof block,out)==sizeof block);
    }
    fclose(out);
    assert(bolt::diskRead(f,h.length,bolt::sectors-1,510,block,3)==-1);
    assert(bolt::diskRead(f,h.length,0xffffffff,512,block,4)==-1);
    assert(bolt::diskRead(f,h.length,0,1,block,511)==511);
    assert(!memcmp(block,f.mem.data()+bolt::page+1,511));
    f.mem[bolt::page+512]^=1;
    assert(!bolt::mountedImage(f,h));
}
