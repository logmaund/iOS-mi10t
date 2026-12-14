// Host unit tests with fake UEFI paths. No devices or firmware calls.
#include "efi.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef NDEBUG
#error Assertions required
#endif
static efi_boot_services table, *BS=&table;
static int image_token;
static efi_handle IMAGE=&image_token;
static uint8_t ios_expected[4][36];
static void print(const char *fmt,...) { (void)fmt; }
#define IOSUSB_PROXY 1
#include "source.h"

static struct ios_loaded image;
static unsigned reads;
static efi_status protocol(efi_handle h,const efi_guid *guid,void **result) {
    (void)guid;
    *result=h==IMAGE?(void *)&image:h;
    return 0;
}
static efi_status read_sector(efi_block_io *self,uint32_t id,uint64_t lba,uint64_t n,void *buf) {
    assert(self->media->media_id==id && lba==7 && n==512);
    ++reads;
    memset(buf,0x33,512);
    return 0;
}

int main(void) {
    table.handle_protocol=protocol;
    uint8_t boot[1024]={3,5,6,0,2,0, 4,1,42,0},data[1024]={0};
    boot[46]=boot[47]=2;
    boot[48]=0x7f;
    boot[49]=0xff;
    boot[50]=4;
    for(unsigned i=0;i<4;i++) ios_expected[i][0]=(uint8_t)(i+1);
    boot[10]=4;
    image.device=boot;
    assert(ios_source());
    memcpy(data,boot,sizeof(data));
    data[10]=1;
    assert(ios_same_usb(data,0));
    assert(!ios_same_usb(data,1));
    data[4]++;
    assert(!ios_same_usb(data,0));
    data[4]--;
    data[1]=0;
    assert(!ios_same_usb(data,0));
    data[1]=5;
    data[8]=0;
    assert(!ios_same_usb(data,0));
    data[8]=42;
    data[49]=1;
    assert(!ios_same_usb(data,0));
    data[49]=0xff;
    data[47]=1;
    assert(!ios_same_usb(data,0));
    efi_block_media media={.present=1,.media_id=42,.logical=1,.block_size=512,.last_block=7};
    efi_block_io disk={.media=&media,.read_blocks=read_sector};
    efi_block_io *r=ios_reader_for(&disk,0);
    assert(!media.read_only && r->media->read_only && !r->write_blocks && !r->flush_blocks);
    uint8_t buf[1024]={0};
    assert(!r->read_blocks(r,42,7,512,buf) && buf[511]==0x33 && reads==1);
    assert(EFI_ERROR(r->read_blocks(r,42,7,1024,buf)));
    assert(EFI_ERROR(r->read_blocks(r,42,UINT64_MAX,512,buf)));
    assert(EFI_ERROR(r->read_blocks(r,42,0,511,buf)));
    assert(EFI_ERROR(r->read_blocks(r,42,0,0,buf)));
    media.media_id++;
    assert(EFI_ERROR(r->read_blocks(r,42,7,512,buf)));
    assert(EFI_ERROR(r->read_blocks(r,43,7,512,buf)));
    media.media_id=42;
    media.last_block++;
    assert(EFI_ERROR(r->read_blocks(r,42,7,512,buf)));
    media.last_block=7;
    media.present=0;
    assert(EFI_ERROR(r->read_blocks(r,42,7,512,buf)));
    assert(reads==1);
    puts("PASS source selection, read-only adapter, bounds, resize, replacement and removal");
    return 0;
}
