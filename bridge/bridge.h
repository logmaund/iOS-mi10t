#pragma once
#include "esp32-hal-tinyusb.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#include <mbedtls/md.h>
#include "menu.h"
#include "pairing.h"

static const uint8_t reportDescriptor[]={TUD_HID_REPORT_DESC_KEYBOARD()};
static uint16_t menuDescriptor(uint8_t *dst,uint8_t *itf) {
    uint8_t ep=tinyusb_get_free_in_endpoint();
    if(!ep) return 0;
    const uint8_t bytes[]={TUD_HID_DESCRIPTOR(*itf,0,HID_ITF_PROTOCOL_KEYBOARD,
        sizeof(reportDescriptor),uint8_t(0x80|ep),8,10)};
    memcpy(dst,bytes,sizeof(bytes));
    ++*itf;
    return sizeof(bytes);
}
extern "C" uint8_t const *tud_hid_descriptor_report_cb(uint8_t) {return reportDescriptor;}
extern "C" uint16_t tud_hid_get_report_cb(uint8_t,uint8_t,hid_report_type_t type,uint8_t *buf,uint16_t n){
    if(type!=HID_REPORT_TYPE_INPUT || n<8) return 0;
    memset(buf,0,8);
    return 8;
}
extern "C" void tud_hid_set_report_cb(uint8_t,uint8_t,hid_report_type_t,const uint8_t *,uint16_t){}

namespace menu {
static bool enabled=false;
static uint32_t bootId,startTime;
static std::atomic<bool> armed{false},lost{false},busy{false},releasing{false};
static std::atomic<uint8_t> pending{0},ack{0};
static std::atomic<bool> live{false},startupEvent{false};
static std::atomic<uint8_t> reason{Waiting};
static Challenge challenge; // Only accessed from the BLE callback task.
static bool sign(const uint8_t *input,size_t len,uint8_t *digest){
    const auto *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    return md && !mbedtls_md_hmac(md,localKey,sizeof(localKey),input,len,digest);
}
class Reader: public BLECharacteristicCallbacks {
    void onRead(BLECharacteristic *c) override {
        uint32_t bits=flags.load();
        uint8_t d[20]={};
        memcpy(d,&bootId,4);
        memcpy(d+4,&bits,4);
        d[8]=!enabled ? Disk : busy || pending ? Busy : armed ? Armed : Idle;
        d[9]=ack;
        esp_fill_random(d+11,9);
        d[10]=0x80 | (startupEvent ? 0x40 : 0) | (enabled ? reason.load() : 0);
        challenge.issue(millis(),d);
        c->setValue(d,sizeof(d));
    }
};
class Buttons: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *c) override {
        auto bytes=c->getValue();
        uint8_t a=challenge.consume(millis(),(const uint8_t*)bytes.data(),bytes.size(),sign);
        if(a && armed && !busy && !pending) pending=a;
    }
};
class Connection: public BLEServerCallbacks {
    void onDisconnect(BLEServer *server) override {
        challenge.valid=false;
        pending=0;
        server->startAdvertising();
    }
};
static void radio(uint32_t id) {
    bootId=id;
    BLEDevice::init("RazerLink");
    auto s=BLEDevice::createServer();
    s->setCallbacks(new Connection);
    const char *uuid="801e7115-12de-4278-99fa-a1a67d5253e0";
    auto service=s->createService(uuid);
    service->createCharacteristic("801e7115-12de-4278-99fa-a1a67d5253e1",BLECharacteristic::PROPERTY_READ)->setCallbacks(new Reader);
    service->createCharacteristic("801e7115-12de-4278-99fa-a1a67d5253e2",BLECharacteristic::PROPERTY_WRITE)->setCallbacks(new Buttons);
    service->start();
    auto ad=BLEDevice::getAdvertising();
    ad->addServiceUUID(uuid);
    ad->setScanResponse(true);
    ad->start();
}
static void disable(void*,esp_event_base_t,int32_t,void*) {
    // USB reset and suspend can precede the first valid configuration.
    if(live) { lost=true; armed=false; pending=0; }
    else startupEvent=true;
}
static void setupMenu(){
    pinMode(0,INPUT_PULLUP);
    delay(200);
    unsigned held=0;
    for(unsigned i=0;i<280;i++){
        if(digitalRead(0)==LOW) ++held;
        else if(held>=5){
            enabled=tinyusb_enable_interface(USB_INTERFACE_HID,TUD_HID_DESC_LEN,menuDescriptor)==ESP_OK;
            break;
        } else held=0;
        delay(10);
    }
    if(enabled) {
        // MSC and keyboard are independent interfaces, with no IAD.
        USB.usbClass(0);
        USB.usbSubClass(0);
        USB.usbProtocol(0);
        USB.onEvent(ARDUINO_USB_STOPPED_EVENT,disable);
        USB.onEvent(ARDUINO_USB_SUSPEND_EVENT,disable);
        startTime=millis();
    }
}
static void serviceMenu(){
    if(!enabled) return;
    static uint32_t downAt;
    static bool down=false;
    static Gate gate;
    uint32_t now=millis(),bits=flags.load();
    bool mounted=(bits & configured) && tud_mounted();
    bool suspended=tud_suspended();
    bool ready=mounted && !suspended && tud_hid_ready();
    reason=gate.step(now-startTime,bits,lost,digitalRead(0)==LOW,mounted,suspended,ready);
    if(reason==Ready) live=true;
    armed=reason==Ready && !lost;
    uint8_t keys[6]={};
    if(down){
        // Always finish an in-flight release, including after disarming.
        if(ready && !releasing && now-downAt>=70){
            releasing=true;
            if(tud_hid_keyboard_report(0,0,keys)) down=false;
            else releasing=false;
        }
        return;
    }
    if(busy) return;
    uint8_t a=pending.exchange(0);
    if(!armed || lost || !usage(a) || (flags.load() & 0x3f80ffffu)) return;
    keys[0]=usage(a);
    busy=true;
    down=tud_hid_keyboard_report(0,0,keys);
    if(down) downAt=now;
    else busy=false;
}
}
extern "C" void tud_hid_report_complete_cb(uint8_t,const uint8_t *r,uint16_t n){
    if(n==8 && r[2]==0 && menu::releasing.exchange(false)){
        ++menu::ack;
        menu::busy=false;
    }
}
