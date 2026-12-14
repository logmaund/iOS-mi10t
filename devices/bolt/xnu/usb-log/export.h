// The preflight exposes only a fixed test string. The returned log stays in RAM.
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
    if (!in || !in->read) {
        print("No input. Normal boot.\n");
        return 0;
    }
    console_attribute(EFI_TEXT_YELLOW);
#ifdef BOLT_WORKERS
    print("USB TEST 11 | Volume for worker test + restart | Wait 8s for shell\n");
#elif defined(BOLT_RUNTIME)
    print("USB TEST 10 | Volume for C runtime test + restart | Wait 8s for shell\n");
#elif defined(BOLT_MULTI)
    print("USB TEST 09 | Volume for library checks + restart | Wait 8s for shell\n");
#elif defined(BOLT_DYNAMIC)
    print("USB TEST 08 | Either volume key for PID 1 checks | Wait 8s for shell\n");
#elif defined(BOLT_ALIGNED)
    print("USB TEST 07 | Either volume key for PID 1 checks | Wait 8s for shell\n");
#elif defined(BOLT_TIMER)
    print("USB TEST 06 | Either volume key for PID 1 checks | Wait 8s for shell\n");
#elif defined(PID1_DIAG)
    print("USB TEST 05 | Either volume key for PID 1 checks | Wait 8s for shell\n");
#else
    print("USB TEST 04 | Either volume key for log | Wait 8s for shell\n");
#endif
    console_attribute(EFI_TEXT_LIGHTGRAY);
    for (int i=0;i<400;i++) {
        log_key k={0,0};
        if (!EFI_ERROR(in->read(in,&k)) && i>=15 && (k.scan==1 || k.scan==2)) return 1;
        BS->stall(20000);
    }
    print("NORMAL BOOT | USB test off\n");
    BS->stall(1500000);
    return 0;
#elif defined(TEST_NORMAL)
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
static uint64_t state_events,completed;
static int wait_event(int ep,size_t length) {
    while (READ_SYSREG(CNTVCT_EL0)<stop_tick) {
        uint32_t msg=UsbDeviceEventNoEvent;
        uint64_t len=0;
        usb_device_event_data data={0};
        efi_status status=USB->handle_event(&msg,&len,&data);
        if (status==(EFI_ERROR_BIT|6)) {BS->stall(100);continue;}
        if (EFI_ERROR(status)) {print("USB event error %x\n",status);return -1;}
        if (msg==UsbDeviceEventDeviceStateChange) {
            state_events++;
            usb_connected=data.device_state==UsbDeviceStateConnected;
            if (state_events<=6) print("USB device state %d\n",(uint64_t)data.device_state);
            if (ep<0 && usb_connected) return 0;
            if (!usb_connected && ep>=0) return -1;
        }
        if (msg==UsbDeviceEventTransferNotification && ep>=0 &&
            data.transfer.endpoint_index==ep) {
            if (data.transfer.status!=UsbDeviceTransferStatusCompleteOK ||
                data.transfer.bytes_completed>length) {
                print("USB transfer status %d bytes %d\n",(uint64_t)data.transfer.status,data.transfer.bytes_completed);
                return -1;
            }
            completed+=data.transfer.bytes_completed;
            return (int)data.transfer.bytes_completed;
        }
        BS->stall(100);
    }
    print("USB timeout at endpoint %x\n",(uint64_t)ep);
    return -1;
}
static int send_log_part(const uint8_t *data,size_t size) {
    if (size>USB_CHUNK) return 0;
    memcpy(usb_tx_buf,data,size);
    return !EFI_ERROR(USB->send(USB_EP_IN,size,usb_tx_buf)) &&
        wait_event(USB_EP_IN,size)==(int)size;
}
static int publish_bytes(const uint8_t *bytes,size_t len) {
    state_events=completed=0;
    stop_tick=READ_SYSREG(CNTVCT_EL0)+90ULL*READ_SYSREG(CNTFRQ_EL0);
    if (!usb_connected && wait_event(-1,0)<0) return 0;
    for (int i=0;i<16;i++) {
        efi_status status=USB->send(USB_EP_OUT,511,usb_rx_buf);
        if (EFI_ERROR(status)) {print("USB receive error %x\n",status);return 0;}
        int n=wait_event(USB_EP_OUT,511);
        if (n<=0) return 0;
        int r=dispatch_log(usb_rx_buf,n,bytes,len,send_log_part);
        if (r!=0) return r>0;
    }
    return 0;
}
static int exchange(const char *phase,const uint8_t *bytes,size_t len) {
    print("%s waiting for Mac | 90s\n",phase);
    int ok=publish_bytes(bytes,len);
    print("%s %s | events %d | USB bytes %d\n",phase,ok?"SENT":"FAILED",state_events,completed);
    return ok;
}
#endif

static int before_kernel(void) {
    print("USB log test selected. PRE before XNU.\n");
#ifdef BOLT
#ifdef BOLT_WORKERS
    static const uint8_t hello[]="BOLT11 PRE PID 1\n";
#elif defined(BOLT_RUNTIME)
    static const uint8_t hello[]="BOLT10 PRE PID 1\n";
#elif defined(BOLT_MULTI)
    static const uint8_t hello[]="BOLT09 PRE PID 1\n";
#elif defined(BOLT_DYNAMIC)
    static const uint8_t hello[]="BOLT08 PRE PID 1\n";
#elif defined(BOLT_ALIGNED)
    static const uint8_t hello[]="BOLT07 PRE PID 1\n";
#elif defined(BOLT_TIMER)
    static const uint8_t hello[]="BOLT06 PRE PID 1\n";
#elif defined(PID1_DIAG)
    static const uint8_t hello[]="BOLT05 PRE PID 1\n";
#else
    static const uint8_t hello[]="BOLT04 PRE CHECKPOINT 80\n";
#endif
    if (!usb_start()) { print("PRE controller unavailable\n");return 0; }
    if (!exchange("PRE",hello,sizeof hello-1)) return 0;
#else
    print("PRE skipped in QEMU. No Qualcomm USB.\n");
#endif
#ifdef PID1_DIAG
    print("Running PID 1 checks before returning to UEFI.\n");
#else
    print("Returning at checkpoint 80 after loading init.\n");
#endif
    BS->stall(1000000);
    return 1;
}

static void returned_log(void) {
    screen_quiet=0;
    print("POST back in UEFI\n");
#ifdef PID1_DIAG
    if (loader_ctx[CTX_REASON]!=0) {
#else
    if (loader_ctx[CTX_REASON]!=2 || loader_ctx[CTX_ESR]!=80) {
#endif
        print("POST unexpected return: reason %d detail %x\n",
              loader_ctx[CTX_REASON],loader_ctx[CTX_ESR]);
        return;
    }
    if (staged_data!=out_buf || staged_len>sizeof out_buf ||
        kernel_part_at>staged_len || kernel_part_len>staged_len-kernel_part_at) {
        print("POST invalid kernel log\n");
        return;
    }
    const char *data=out_buf+kernel_part_at;
#ifdef PID1_DIAG
    if (!contains_text(data,kernel_part_len,"BOLT05 BEGIN PID 1\n") ||
        !contains_text(data,kernel_part_len,"BOLT05 END PID 1\n") ||
        contains_text(data,kernel_part_len,"panic(cpu") ||
        contains_text(data,kernel_part_len,"--- panic buffer ---")) {
        print("POST missing PID 1 output or panic\n");
        return;
    }
#if defined(BOLT_TIMER) && !defined(BOLT)
    if (contains_text(data,kernel_part_len,"virtual timer on PPI 27"))
        print("QEMU confirmed virtual timer on PPI 27\n");
#endif
    print("POST PID 1 log ready | framed bytes %d\n",kernel_part_len);
#else
    if (!contains_text(data,kernel_part_len,"--- BOLT04 checkpoint 80 after load_init_program ---") ||
        !contains_text(data,kernel_part_len,"load_init_program: attempting to load /sbin/launchd")) {
        print("POST missing init or checkpoint evidence\n");
        return;
    }
    print("POST confirmed checkpoint 80 and init log | framed bytes %d\n",kernel_part_len);
#endif
#ifdef BOLT
    exchange("POST",(const uint8_t *)staged_data,staged_len);
#endif
}
