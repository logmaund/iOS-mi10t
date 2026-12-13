#pragma once
#include "esp32-hal-tinyusb.h"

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
