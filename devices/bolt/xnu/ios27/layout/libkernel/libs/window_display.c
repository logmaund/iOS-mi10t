// This translation unit uses only the MIG transport from the local hakios
// qemu-init. All graphics are software BGRA in the guest's mapped IOSurface.
#define length window_length
#define append window_append
#define copy_bytes window_copy
#include "display_transport.h"
#include "byte_strings.h"
#include "window_paint.h"

size_t window_length(const char *s) { return strlen(s); }
size_t window_append(char *line,size_t at,size_t size,const char *text) {
    while(at+1<size && *text) line[at++]=*text++;
    line[at]=0;
    return at;
}
void window_copy(void *dst,const void *src,size_t count) {
    if(count) memcpy(dst,src,count);
}
#define DISPLAY(e) do { if(!(e)) { say("Window transport failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)
#ifdef LAB_COMPOSITION
#include "layer_display.h"
#endif
static struct {
    uint32_t framebuffer,surfaces,sid,pitch;
    uint32_t *pixels;
    unsigned swaps;
} panel;
static uint32_t open_class(uint32_t port,const char *name) {
    uint32_t service=service_of_class(port,name);
    if(!service) return 0;
    uint32_t client=open_service(service);
    release(service);
    return client;
}
int lab_window_open(void) {
    union message msg;
    long code;
    uint32_t host=trap8(TRAP_host_self,0,0,0,0,0,0,0,0);
    uint32_t main=call_for_port(host,MIG_host_get_io_main,&msg,sizeof(struct header),&code);
    release(host);
    DISPLAY(main);
    panel.framebuffer=open_class(main,"IOMobileFramebuffer");
    panel.surfaces=open_class(main,"IOCoreSurfaceRoot");
    release(main);
    DISPLAY(panel.framebuffer && panel.surfaces);
    uint64_t size[2]={0};
    DISPLAY(!connect_method(panel.framebuffer,FB_DISPLAY_SIZE,NULL,0,NULL,0,size,2,NULL,0));
    DISPLAY(size[0]==WIDTH && size[1]==HEIGHT);
    static const char properties[]=
        "<dict><key>IOSurfaceWidth</key><integer>1125</integer>"
        "<key>IOSurfaceHeight</key><integer>2436</integer>"
        "<key>IOSurfaceBytesPerElement</key><integer>4</integer>"
        "<key>IOSurfaceBytesPerRow</key><integer>4500</integer>"
        "<key>IOSurfacePixelFormat</key><integer>1111970369</integer>"
        "<key>IOSurfaceAllocSize</key><integer>10962000</integer></dict>";
    uint8_t info[512]={0};
    DISPLAY(!connect_method(panel.surfaces,SURFACE_CREATE,NULL,0,properties,sizeof(properties),NULL,0,info,sizeof(info)));
    memcpy(&panel.pixels,info,8);
    memcpy(&panel.sid,info+0x18,4);
    memcpy(&panel.pitch,info+0x28,4);
    DISPLAY(panel.pixels && panel.sid && panel.pitch==WIDTH*4);
    return 1;
}
static int window_swap(void) {
    uint8_t request[SWAP_SIZE]={0};
    uint64_t token=0;
    DISPLAY(!connect_method(panel.framebuffer,FB_SWAP_BEGIN,NULL,0,NULL,0,&token,1,NULL,0));
    uint32_t rect[]={0,0,WIDTH,HEIGHT}, one=1;
    memcpy(request+0x50,&token,4);
    memcpy(request+0x54,&panel.sid,4);
    memcpy(request+0x64,rect,16);
    memcpy(request+0xa4,&one,4);
    memcpy(request+0xc4,rect,16);
    memcpy(request+0x104,&one,4);
    DISPLAY(!connect_method(panel.framebuffer,FB_SWAP_END,NULL,0,request,sizeof(request),NULL,0,NULL,0));
    return 1;
}
#ifdef LAB_ROOT_LAYOUT
// A bounds-only transaction on the UIView's backing model. Neither a new
// display connection nor a second IOSurface is used.
extern int lab_root_layout_frame(void *,double *);
extern void lab_visibility_tick(void);
static Layer root_layer;
static Model root_model;
void *lab_root_layer_open(void *cls) {
    if(!cls || !panel.pixels || panel.swaps || root_layer.model) return NULL;
    root_layer.opaque[0]=cls;
    root_layer.model=&root_model;
    return &root_layer;
}
Bounds lab_root_read_bounds(Layer *layer) {
    if(layer!=&root_layer || layer->model!=&root_model) return (Bounds){0};
    return layer->model->bounds;
}
int lab_root_draw(void *raw,unsigned width) {
    Layer *layer=raw;
    DISPLAY(layer==&root_layer && panel.pixels && !panel.swaps);
    lab_ca_current=&tx;
    tx=(Transaction){.depth=&tx.nesting,.layout_only=1};
    lab_ca_begin();
    lab_ca_bounds(layer,NULL,(Bounds){0,0,width,HEIGHT});
    lab_ca_commit();
    DISPLAY(!tx.failed && tx.commits==1 && !tx.nesting && !tx.count);
    double frame[4]={0};
    DISPLAY(lab_root_layout_frame(layer,frame));
    DISPLAY(frame[0]==0 && frame[1]==0 && frame[2]==width && frame[3]==HEIGHT);
    // The diagnostic brushes are fixed. Only the child's layout controls coverage.
    box(panel.pixels,0,0,WIDTH,HEIGHT,0x14233e);
    box(panel.pixels,frame[0],frame[1],frame[2],frame[3],0x38cba1);
    DISPLAY(window_swap());
    say(width==375?"WINDOW root child width 375\n":"WINDOW root child width 750\n");
    lab_visibility_tick();
    return 1;
}
#endif
#ifdef LAB_HOME
#include "daybreak.h"
#endif
#ifdef LAB_VISIBILITY
static unsigned paints;
// Read the entire live IOSurface independently of the event adapter. The
// second swap releases it, so the resumed frame is checked on the host.
int lab_window_sample(unsigned expected,uint64_t *digest) {
    DISPLAY(paints==expected && panel.swaps==expected);
    if(!digest) return expected==2 && !panel.pixels;
    DISPLAY(panel.pixels && expected==1);
    const volatile uint32_t *pixels=panel.pixels;
    uint64_t h=14695981039346656037ULL;
    for(unsigned i=0;i<WIDTH*HEIGHT;i++) h=(h^pixels[i])*1099511628211ULL;
    *digest=h;
    return 1;
}
#endif
int lab_window_present(unsigned step) {
    DISPLAY(step<2 && step==panel.swaps && panel.pixels);
#ifdef LAB_VISIBILITY
    paints++;
#endif
#ifdef LAB_COMPOSITION
    if(step) landscape(panel.pixels);
#endif
    paint_window(panel.pixels,step);
#ifdef LAB_COMPOSITION
    DISPLAY(lab_compose(step,1,panel.pixels));
#endif
    DISPLAY(window_swap());
    panel.swaps++;
    if(panel.swaps==2) {
#ifdef LAB_HOME
        DISPLAY(home_loop());
#endif
        release(panel.surfaces);
        release(panel.framebuffer);
        panel.pixels=NULL;
    }
    return 1;
}
