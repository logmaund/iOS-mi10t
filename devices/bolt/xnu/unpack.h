#include "LzmaDec.h"
static uint8_t boot_blob[PAYLOAD_MAX_SIZE] __attribute__((aligned(16)));
extern const uint8_t compressed_blob[COMPRESSED_SIZE];
static uint64_t workspace[8192];
static void *reserve_probs(ISzAllocPtr allocator, size_t n) {
    return n<=sizeof(workspace) ? workspace : NULL;
}
static void release_probs(ISzAllocPtr allocator, void *p) {}
static int unpack_kernel(void) {
    const ISzAlloc alloc={reserve_probs,release_probs};
    SizeT out_len=sizeof(boot_blob), in_len=COMPRESSED_SIZE-13;
    ELzmaStatus status=LZMA_STATUS_NOT_SPECIFIED;
    int rc=LzmaDecode(boot_blob,&out_len,compressed_blob+13,&in_len,
        compressed_blob,5,LZMA_FINISH_END,&status,&alloc);
    return rc==SZ_OK && out_len==sizeof(boot_blob) && in_len==COMPRESSED_SIZE-13 &&
        status==LZMA_STATUS_FINISHED_WITH_MARK;
}
