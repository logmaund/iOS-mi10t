// Simulate the firmware events, button reads and clock with the Bolt code enabled.
#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "efi.h"
static efi_system_table table,*ST=&table;
static efi_boot_services services,*BS=&services;
static uint64_t ticks,starts,wire_n;
static uint8_t rx[65536],tx[65536],wire[131072];
static char out_buf[65540];
static const char *staged_data=out_buf;
static uint64_t staged_len,kernel_part_at,kernel_part_len;
static int screen_quiet;
enum { CTX_REASON, CTX_ESR };
static uint64_t loader_ctx[2];
#define BOLT 1
#define READ_SYSREG(x) (x)
#define CNTVCT_EL0 ticks
#define CNTFRQ_EL0 1000000ULL
#define EFI_TEXT_LIGHTGRAY 7
#define EFI_TEXT_YELLOW 14
static void console_attribute(int a) {(void)a;}
static void print(const char *msg,...) {(void)msg;}
#include "export.h"
static uint8_t pending;
static int connected,drop;
static uint64_t length;
static uint16_t scan;
static efi_status read_key(log_input *in,log_key *k) {
    k->scan=scan;
    return 0;
}
static efi_status stall(uint64_t n) {ticks+=n;return 0;}
static efi_status start(usb_device_descriptor_set *s) {
    assert(s->string_count==5);
    starts++;
    return 0;
}
static efi_status allocate(uint64_t n,void **buf) {
    static int next;
    assert(n==sizeof rx);
    *buf=next++?tx:rx;
    return 0;
}
static efi_status submit(uint8_t ep,uint64_t n,void *buf) {
    pending=ep;
    length=n;
    if (ep==USB_EP_IN) {
        assert(n<=sizeof tx && wire_n+n<=sizeof wire);
        memcpy(wire+wire_n,buf,n);
        wire_n+=n;
    } else {
        assert(ep==USB_EP_OUT && n>=6);
        memcpy(buf,"upload",6);
        length=6;
    }
    return 0;
}
static efi_status event(uint32_t *kind,uint64_t *len,usb_device_event_data *v) {
    if (drop) return EFI_ERROR_BIT|6;
    if (!connected) {
        *kind=UsbDeviceEventDeviceStateChange;
        v->device_state=UsbDeviceStateConnected;
        connected=1;
    } else {
        assert(pending);
        *kind=UsbDeviceEventTransferNotification;
        v->transfer.endpoint_index=pending;
        v->transfer.status=UsbDeviceTransferStatusCompleteOK;
        v->transfer.bytes_completed=length;
        pending=0;
    }
    return 0;
}
static efi_status locate(const efi_guid *g,void *reg,void **out) {
    static usb_device_protocol p={.start_ex=start,.allocate_transfer_buffer=allocate,
        .send=submit,.handle_event=event};
    *out=&p;
    return 0;
}
int main(void) {
    log_input in={.read=read_key};
    table.con_in=&in;
    services.stall=stall;
    services.locate_protocol=locate;
    assert(!request_log_mode() && !starts);
    scan=1;assert(request_log_mode()==1);
    scan=2;assert(request_log_mode()==1);
    assert(before_kernel() && starts==1);
#ifdef BOLT_WORKERS
    const char *expected="BOLT11 PRE PID 1\n";
#elif defined(BOLT_RUNTIME)
    const char *expected="BOLT10 PRE PID 1\n";
#elif defined(BOLT_MULTI)
    const char *expected="BOLT09 PRE PID 1\n";
#elif defined(BOLT_DYNAMIC)
    const char *expected="BOLT08 PRE PID 1\n";
#elif defined(BOLT_ALIGNED)
    const char *expected="BOLT07 PRE PID 1\n";
#elif defined(BOLT_TIMER)
    const char *expected="BOLT06 PRE PID 1\n";
#elif defined(PID1_DIAG)
    const char *expected="BOLT05 PRE PID 1\n";
#else
    const char *expected="BOLT04 PRE CHECKPOINT 80\n";
#endif
    assert(wire_n==strlen(expected)+16 && !memcmp(wire+12,expected,strlen(expected)));
    wire_n=0;
    returned_log();
    assert(!wire_n);
    loader_ctx[CTX_REASON]=2;
    loader_ctx[CTX_ESR]=20;
    returned_log();
    assert(!wire_n);
    loader_ctx[CTX_ESR]=80;
    loader_ctx[CTX_REASON]=1;
    returned_log();
    assert(!wire_n);
    loader_ctx[CTX_REASON]=2;
    returned_log();
    assert(!wire_n);
    staged_len=kernel_part_len=sizeof out_buf;
    memset(out_buf,'k',sizeof out_buf);
#ifdef PID1_DIAG
    const char *msg="BOLT05 BEGIN PID 1\n";
    memcpy(out_buf+100,msg,strlen(msg));
    loader_ctx[CTX_REASON]=0;
    returned_log();
    assert(!wire_n);
    msg="BOLT05 END PID 1\n";
    memcpy(out_buf+500,msg,strlen(msg));
    loader_ctx[CTX_REASON]=1;
    returned_log();
    assert(!wire_n);
    loader_ctx[CTX_REASON]=0;
    memcpy(out_buf+800,"panic(cpu",9);
    returned_log();
    assert(!wire_n);
    memset(out_buf+800,'k',9);
#else
    const char *msg="--- BOLT04 checkpoint 80 after load_init_program ---";
    memcpy(out_buf+500,msg,strlen(msg));
    returned_log();
    assert(!wire_n);
    msg="load_init_program: attempting to load /sbin/launchd";
    memcpy(out_buf+100,msg,strlen(msg));
    loader_ctx[CTX_ESR]=21;
    returned_log();
    assert(!wire_n);
    loader_ctx[CTX_ESR]=80;
#endif
    kernel_part_at=staged_len+1;
    returned_log();
    assert(!wire_n);
    kernel_part_at=0;
    returned_log();
    assert(starts==1 && wire_n==sizeof out_buf+16 && !memcmp(wire+12,out_buf,sizeof out_buf));
    drop=1;
    uint64_t begin=ticks;
    assert(!publish_bytes((const uint8_t *)expected,strlen(expected)));
    assert(ticks-begin==90000000);
    puts("PASS normal boot, both keys, PRE, checkpoint match and mismatch, no empty log, two-chunk POST, one startup, 90s timeout");
}
