// Test-only bridge. Use the pinned DarwinBoot code and stage data, never enter XNU.
#include "BootArgs.h"
#include "WindowSize.h"
#define STATIC static
#define CONST const
#define VOID void
#define MAX_UINT64 UINT64_MAX
#define ZeroMem(p,n) __builtin_memset(p,0,n)
#define SIZE_16KB 16384ULL
#define EFI_PAGE_SIZE 4096ULL
#define ALIGN_VALUE(v,a) (((v)+(a)-1)&~((a)-1))
typedef uint64_t UINTN;
typedef int EFI_STATUS;
enum { EFI_SUCCESS, EFI_COMPROMISED_DATA, EFI_UNSUPPORTED };
enum { PixelBlueGreenRedReserved8BitPerColor = 1 };
// Adapters for live scalar fields, never cast firmware protocol pointers.
typedef struct {
    UINT32 HorizontalResolution, VerticalResolution, PixelsPerScanLine, PixelFormat;
} EFI_GRAPHICS_OUTPUT_MODE_INFORMATION;
typedef struct {
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *Info;
    UINT64 SizeOfInfo, FrameBufferBase, FrameBufferSize;
} Mode;
typedef struct { Mode *Mode; } EFI_GRAPHICS_OUTPUT_PROTOCOL;
#include "BootVideo.h"
#include "place.inc"
#include "tree.inc"
#define SPAN 0x800000ULL
#define VIRTUAL 0xfffffff004000000ULL
#define WINDOW 0x10000000ULL
#define AREA 16384
_Static_assert(sizeof(DARWIN_BOOT_ARGS)==1152 && TREE_BYTES+4096<=AREA,"fit");
_Static_assert(sizeof(((DARWIN_BOOT_ARGS*)0)->CommandLine)==1024,"command");
_Static_assert(offsetof(DARWIN_BOOT_ARGS,BootFlags)==1136,"tail");

// Input is the current framebuffer base, bytes, width, height, stride and format.
int get_video(const UINT64 *in, UINT64 *out) {
    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION info={in[2],in[3],in[4],in[5]};
    Mode m={&info,sizeof(info),in[0],in[1]};
    EFI_GRAPHICS_OUTPUT_PROTOCOL gop={&m};
    return DarwinBootVideoFromGop(&gop,out);
}

// Store a sparse ADT as runs of nonzero data. The generated table never comes
// from a device. Compare every expanded byte, including the zero-filled holes.
static int tree_check(unsigned char *to, UINT64 base, int write) {
    unsigned offset=0, p=0;
    const UINT64 size=WINDOW;
    while (p<sizeof(runs)) {
        if (sizeof(runs)-p<3) return 0;
        unsigned start=runs[p]+256u*runs[p+1], n=runs[p+2];
        p+=3;
        if (start<offset || start+n>TREE_BYTES || p+n>sizeof(runs)) return 0;
        while (offset<start+n) {
            unsigned char b=offset<start ? 0 : runs[p++];
            if (offset-BASE_OFFSET<8u) b=((const unsigned char*)&base)[offset-BASE_OFFSET];
            if (offset-SIZE_OFFSET<8u) b=((const unsigned char*)&size)[offset-SIZE_OFFSET];
            if(write) to[offset]=b;
            else if(((volatile unsigned char*)to)[offset]!=b) return 0;
            ++offset;
        }
    }
    return offset==TREE_BYTES;
}

int stage04(unsigned char *buf, UINT64 base, const UINT64 *video, int write) {
    if(!base || (base&0x1fffff) || base>UINT64_MAX-WINDOW || !DarwinWindowSizeValid(WINDOW)) return 1;
    const KERNEL kernel={.Base=VIRTUAL,.End=VIRTUAL+SPAN};
    LAYOUT l;
    PlaceImage(base,&kernel,TREE_BYTES,0,0,0,0,&l);
    if(l.Args!=base+SPAN || l.Tree!=l.Args+4096 || l.Used!=SPAN+AREA || l.Used>WINDOW-0x200000) return 2;
    DARWIN_BOOT_ARGS expected={0};
    expected.Revision=2; expected.Version=2;
    expected.VirtualBase=kernel.Base; expected.PhysicalBase=base;
    expected.TopOfKernelData=base+l.Used;
    expected.MemorySize=expected.MemorySizeActual=WINDOW;
    expected.DeviceTree=kernel.Base+(l.Tree-base);
    expected.DeviceTreeLength=TREE_BYTES;
    for (unsigned i=0;i<6;i++) expected.Video[i]=video[i];
    expected.CommandLine[0]='-'; expected.CommandLine[1]='v';
    if (write) {
        ZeroMem(buf,AREA);
        __builtin_memcpy(buf,&expected,sizeof(expected));
        if (!tree_check(buf+4096,base,1)) return 3;
    }
    for (unsigned i=0;i<4096;i++) {
        unsigned char b=i<sizeof(expected) ? ((unsigned char*)&expected)[i] : 0;
        if(((volatile unsigned char*)buf)[i]!=b) return 4;
    }
    return tree_check(buf+4096,base,0) ? 0 : 5;
}
#ifdef TEST_HOST
#include <assert.h>
int main(void) {
    UINT64 input[]={0x9d400000,0xe10000,1440,2560,1440,1}, video[6];
    unsigned char buf[AREA];
    assert(!get_video(input,video)&&video[1]==1&&video[2]==5760);
    assert(!stage04(buf,0x80000000,video,1));
    assert(!stage04(buf,0x80000000,video,0));
    buf[1144]^=1;
    assert(stage04(buf,0x80000000,video,0)==4);
    buf[1144]^=1;
    buf[4096+BASE_OFFSET]^=1;
    assert(stage04(buf,0x80000000,video,0)==5);
    assert(stage04(buf,0x80001000,video,1)==1);
    assert(stage04(buf,0xffffffffffe00000ULL,video,1)==1);
    input[1]--;
    assert(get_video(input,video)==EFI_COMPROMISED_DATA);
}
#endif
