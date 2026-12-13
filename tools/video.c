// Host-only protocol stand-ins for the fields read by the original BootVideo.h.
// Do not link this harness into firmware. No physical addresses are dereferenced.
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "BootArgs.h"
#define STATIC static
#define CONST const
#define MAX_UINT64 UINT64_MAX
#define ZeroMem(p,n) memset(p,0,n)
typedef int EFI_STATUS;
enum { EFI_SUCCESS, EFI_COMPROMISED_DATA, EFI_UNSUPPORTED };
enum { PixelBlueGreenRedReserved8BitPerColor = 1 };
typedef struct {
    UINT32 HorizontalResolution, VerticalResolution, PixelsPerScanLine, PixelFormat;
} EFI_GRAPHICS_OUTPUT_MODE_INFORMATION;
typedef struct {
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *Info;
    UINT64 SizeOfInfo, FrameBufferBase, FrameBufferSize;
} HostMode;
typedef struct { HostMode *Mode; } EFI_GRAPHICS_OUTPUT_PROTOCOL;
#include "BootVideo.h"

int main(int argc, char **argv) {
    assert(argc == 7);
    UINT64 v[6];
    for (int i=0; i<6; ++i) v[i]=strtoull(argv[i+1],NULL,0);
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION info = {v[0], v[1], v[2], v[3]};
    HostMode mode = {&info, sizeof(info), v[4], v[5]};
    EFI_GRAPHICS_OUTPUT_PROTOCOL gop = {&mode};
    DARWIN_BOOT_ARGS args = {0};
    UINT64 expected[] = {v[4], 1, v[2]*4, v[0], v[1], 32};
    assert(DarwinBootVideoFromGop(&gop,args.Video)==EFI_SUCCESS);
    assert(memcmp(expected,args.Video,sizeof(expected))==0);
    mode.FrameBufferSize = v[2]*4*v[1]-1;
    assert(DarwinBootVideoFromGop(&gop,args.Video)==EFI_COMPROMISED_DATA);
    mode.FrameBufferSize = v[5];
    info.PixelsPerScanLine = v[0]-1;
    assert(DarwinBootVideoFromGop(&gop,args.Video)==EFI_COMPROMISED_DATA);
    info.PixelsPerScanLine = v[2];
    info.PixelFormat = 0;
    assert(DarwinBootVideoFromGop(&gop,args.Video)==EFI_UNSUPPORTED);
    UINT64 empty[6] = {0};
    assert(memcmp(empty,args.Video,sizeof(empty))==0);
}
