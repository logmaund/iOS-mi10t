#pragma once
#include "usb_keyboard.h"
#include "enter_button.h"

namespace local_enter {
static EnterButton button;
static bool enabled=false;
static void begin() {
    pinMode(0,INPUT_PULLUP);
    enabled=tinyusb_enable_interface(USB_INTERFACE_HID,TUD_HID_DESC_LEN,menuDescriptor)==ESP_OK;
    if(enabled) {
        USB.usbClass(0);
        USB.usbSubClass(0);
        USB.usbProtocol(0);
    }
    Serial.printf("BOOT_ENTER enabled=%u\n",unsigned(enabled));
}
static bool report(bool down) {
    uint8_t keys[6]={};
    if(down) keys[0]=HID_KEY_ENTER;
    return tud_hid_keyboard_report(0,0,keys);
}
static void tick() {
    if(!enabled) return;
    bool ready=tud_mounted() && !tud_suspended() && tud_hid_ready();
    button.poll(millis(),digitalRead(0)==LOW,ready,report);
}
}
