// Only active on explicit local selection, after XNU has returned to the loader.
#include "reply.h"
typedef struct {uint16_t scan, unicode;} log_key;
typedef struct log_input {
    void *reset;
    efi_status (EFIAPI *read)(struct log_input *,log_key *);
    void *wait;
} log_input;

static int request_log_mode(void) {
#ifdef BOLT
    log_input *in=ST->con_in;
    if (!in || !in->read) return 0;
    print("Tap Volume Down in 6 seconds for USB log test. Wait for normal boot.\n");
    for (int i=0;i<300;i++) {
        log_key k={0,0};
        if (!EFI_ERROR(in->read(in,&k)) && i>=15 && k.scan==2) return 1;
        BS->stall(20000);
    }
    return 0;
#else
    return 1;
#endif
}

static int contains_text(const char *p,size_t size,const char *s) {
    for (size_t i=0;i<size;i++) {
        size_t j=0;
        while (j<size-i && s[j] && s[j]==p[i+j]) ++j;
        if (!s[j]) return 1;
    }
    return 0;
}

#ifdef BOLT
#include "usb_start.h"
static uint64_t stop_tick;
static int wait_event(int ep,size_t length) {
    while (READ_SYSREG(CNTVCT_EL0)<stop_tick) {
        uint32_t msg=UsbDeviceEventNoEvent;
        uint64_t len=0;
        usb_device_event_data data={0};
        efi_status status=USB->handle_event(&msg,&len,&data);
        if (status==(EFI_ERROR_BIT|6)) {BS->stall(100);continue;} // EFI_NOT_READY
        if (EFI_ERROR(status)) return -1;
        if (msg==UsbDeviceEventDeviceStateChange) {
            usb_connected=data.device_state==UsbDeviceStateConnected;
            if (ep<0 && usb_connected) return 0;
            if (!usb_connected && ep>=0) return -1;
        }
        if (msg==UsbDeviceEventTransferNotification && ep>=0 &&
            data.transfer.endpoint_index==ep) {
            if (data.transfer.status!=UsbDeviceTransferStatusCompleteOK ||
                data.transfer.bytes_completed>length) return -1;
            return (int)data.transfer.bytes_completed;
        }
        BS->stall(100);
    }
    return -1;
}
static int send_log_part(const uint8_t *data,size_t size) {
    if (size>USB_CHUNK) return 0;
    memcpy(usb_tx_buf,data,size);
    return !EFI_ERROR(USB->send(USB_EP_IN,size,usb_tx_buf)) &&
        wait_event(USB_EP_IN,size)==(int)size;
}
static void publish_log(void) {
    if (!usb_start()) {print("USB log: controller unavailable\n"); return;}
    print("USB log ready. Mac direct. Waiting 120 seconds.\n");
    stop_tick=READ_SYSREG(CNTVCT_EL0)+120ULL*READ_SYSREG(CNTFRQ_EL0);
    if (wait_event(-1,0)<0) {print("USB log: no connection\n");return;}
    for (int i=0;i<16;i++) {
        if (EFI_ERROR(USB->send(USB_EP_OUT,511,usb_rx_buf))) break;
        int n=wait_event(USB_EP_OUT,511);
        if (n<=0) break;
        int r=dispatch_log(usb_rx_buf,n,(const uint8_t *)staged_data,staged_len,send_log_part);
        if (r>0) {print("USB log sent\n");return;}
        if (r<0) break;
    }
    print("USB log transfer incomplete\n");
}
#endif
static void returned_log(void) {
    screen_quiet=0;
    if (!kernel_part_len || staged_data!=out_buf || staged_len>sizeof(out_buf) ||
        kernel_part_at>staged_len || kernel_part_len>staged_len-kernel_part_at) {
        print("USB log: kernel returned without a valid log\n");
        return;
    }
    const char *data=out_buf+kernel_part_at;
    print("Returned kernel log: %d bytes\n",kernel_part_len);
    if (contains_text(data,kernel_part_len,"loader_return_after expired"))
        print("BOLT timer marker in kernel log\n");
#ifdef BOLT
    publish_log();
#endif
}
