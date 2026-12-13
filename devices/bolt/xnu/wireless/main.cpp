#include <Arduino.h>
#include <WiFi.h>
#include <USB.h>
#include <USBMSC.h>
#include <Preferences.h>
#include <atomic>
#include <esp_partition.h>
#include <mbedtls/pk.h>
#include <mbedtls/md.h>
#include <mbedtls/sha256.h>
#include "pairing.h"
#include "local_enter.h"

static bool verifySignature(const uint8_t *msg,size_t n,const uint8_t *sig,size_t size) {
    mbedtls_pk_context pk;
    mbedtls_pk_init(&pk);
    uint8_t hash[32];
    bool ok=!mbedtls_pk_parse_public_key(&pk,publicKey,sizeof publicKey) &&
            !mbedtls_sha256_ret(msg,n,hash,0) &&
            !mbedtls_pk_verify(&pk,MBEDTLS_MD_SHA256,hash,sizeof hash,sig,size);
    mbedtls_pk_free(&pk);
    return ok;
}
#include "stage.h"

static uint8_t scratch[bolt::page];
struct Flash {
    const esp_partition_t *p;
    bool erase(uint32_t i) {return esp_partition_erase_range(p,i,bolt::page)==ESP_OK;}
    bool read(uint32_t i,void *dst,uint32_t n) {return esp_partition_read(p,i,dst,n)==ESP_OK;}
    bool write(uint32_t i,const void *src,uint32_t n) {return esp_partition_write(p,i,src,n)==ESP_OK;}
    bool compare(uint32_t i,const void *data,uint32_t n) {
        return read(i,scratch,n) && !memcmp(scratch,data,n);
    }
    bool check(uint32_t n,const uint8_t *want) {
        uint8_t hash[32];
        mbedtls_sha256_context c;
        mbedtls_sha256_init(&c);
        bool ok=!mbedtls_sha256_starts_ret(&c,0);
        for (uint32_t i=0;ok && i<n;i+=sizeof scratch) {
            uint32_t size=n-i<sizeof scratch?n-i:sizeof scratch;
            ok=read(bolt::page+i,scratch,size) && !mbedtls_sha256_update_ret(&c,scratch,size);
            if (!(i%65536)) delay(1);
        }
        ok=ok && !mbedtls_sha256_finish_ret(&c,hash) && !memcmp(hash,want,32);
        mbedtls_sha256_free(&c);
        return ok;
    }
} flash;
static bolt::Header image;
struct Link {
    WiFiClient &client;
    uint32_t start;
    uint8_t request[16];
    uint8_t mode;
    bool take(void *dst,size_t n) {
        uint32_t last=millis();
        while (n) {
            if (millis()-last>12000 || millis()-start>180000) return false;
            int count=client.read((uint8_t*)dst,n);
            if (count<=0) {
                if (!client.connected()) return false;
                delay(2);
                continue;
            }
            dst=(uint8_t*)dst+count;
            n-=count;
            last=millis();
        }
        return true;
    }
    bool sendByte(uint8_t b) {mode=b; return client.write(b)==1;}
    bool tag(char kind,const uint8_t *nonce) {
        uint8_t msg[66],mac[32];
        msg[0]=kind;
        memcpy(msg+1,request,16);
        memcpy(msg+17,nonce,16);
        if (kind=='R') {msg[33]=mode; memcpy(msg+34,image.digest,32);}
        return !mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),linkKey,
            sizeof linkKey,msg,kind=='R'?66:33,mac) && client.write(mac,32)==32;
    }
};

static void stage() {
    WiFi.persistent(false);
    if (WiFi.mode(WIFI_AP) && WiFi.softAP(ssid,password,1,0,1)) {
        WiFiServer server(bolt::port);
        server.begin();
        Serial.println("STAGE ready");
        uint32_t start=millis();
        while (millis()-start<120000) {
            WiFiClient client=server.available();
            if (!client) {delay(20); continue;}
            Link link{client,millis()};
            uint8_t nonce[16];
            esp_fill_random(nonce,sizeof nonce);
            bool current=bolt::mountedImage(flash,image);
            bool ok=link.take(link.request,16) && client.write(nonce,16)==16 && link.tag('H',nonce) &&
                bolt::receive(flash,link,nonce,current?&image:nullptr) &&
                bolt::mountedImage(flash,image) && link.tag('R',nonce);
            Serial.printf("STAGE verified=%u\n",unsigned(ok));
            delay(750);
            client.stop();
            if (ok) break;
        }
        server.end();
    }
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
}

static USBMSC drive;
static bool online=false;
static Preferences prefs;
static std::atomic<uint32_t> flags{0};
struct Entry { uint32_t id,seen; };
struct History { Entry entries[12]; } history{};
static bool logging=false;
extern "C" bool tud_msc_is_writable_cb(uint8_t) {return false;}
static int32_t denyWrite(uint32_t,uint32_t,uint8_t*,uint32_t) {
    flags.fetch_or(1u<<19);
    return -1;
}
static int32_t serve(uint32_t lba,uint32_t off,void *dst,uint32_t n) {
    int32_t count=bolt::diskRead(flash,image.length,lba,off,dst,n);
    if (count>0) {
        uint64_t a=uint64_t(lba)*512+off,b=a+n;
        uint32_t mask=(1u<<17) | (a<512?1u<<18:0);
        for (unsigned i=0;i<16;i++) {
            uint64_t pos=(image.first+(image.last-image.first)*i/15)*512ULL;
            if (a<=pos && b>=pos+512) mask|=1u<<i;
        }
        flags.fetch_or(mask);
    }
    return count;
}
static void mounted(void*,esp_event_base_t,int32_t,void*) {flags.fetch_or(1u<<16);}
static bool persist() {return prefs.putBytes("history",&history,sizeof history)==sizeof history;}
void setup() {
    Serial.begin(115200);
    pinMode(0,INPUT_PULLUP);
    flash.p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,(esp_partition_subtype_t)0x40,"stage");
    if (!flash.p || flash.p->address!=0x130000 || flash.p->size!=0x540000) return;
    // Start unpressed. Hold BOOT for >= 600 ms within the first 3 seconds.
    uint32_t start=millis(),last=start;
    while (millis()-start<3000) {
        if (digitalRead(0)==HIGH) last=millis();
        else if (millis()-last>=600) {stage(); break;}
        delay(10);
    }
    if (!bolt::mountedImage(flash,image) || WiFi.getMode()!=WIFI_OFF) return;
    logging=prefs.begin("efistat",false);
    if (logging) {
        if (prefs.getBytesLength("history")==sizeof history)
            prefs.getBytes("history",&history,sizeof history);
        auto &e=history.entries;
        memmove(e+1,e,11*sizeof(Entry));
        e[0]={e[1].id+1,0};
        logging=persist();
    }
    local_enter::begin();
    USB.productName("Razer XNU RAM boot");
    USB.onEvent(ARDUINO_USB_STARTED_EVENT,mounted);
    drive.vendorID("S3");
    drive.productID("XNU RAM Boot");
    drive.productRevision("1.2");
    drive.onRead(serve);
    drive.onWrite(denyWrite);
    drive.mediaPresent(true);
    online=drive.begin(bolt::sectors,512) && USB.begin();
    if (online) flags.fetch_or(1u<<22);
}
void loop() {
    if (online) {
        local_enter::tick();
        uint32_t value=flags.load();
        if (history.entries[0].seen!=value) {
            history.entries[0].seen=value;
            if (logging) logging=persist();
        }
    }
    static unsigned ticks=0;
    if (ticks++%200==0) {
        Serial.printf("BOLT ready=%u bytes=%u radio=%u saved=%u",unsigned(online),
            online?image.length:0,unsigned(WiFi.getMode()),unsigned(logging));
        for (auto &e:history.entries) if(e.id) Serial.printf(" %u:%05x",e.id,e.seen);
        Serial.println();
    }
    delay(5);
}
