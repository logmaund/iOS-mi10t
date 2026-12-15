// Minimal model-layer storage behind the pinned QuartzCore entry points.
// One implicit main-thread transaction per event, no background render server.
typedef struct { double x,y; } Point;
typedef struct { double x,y,w,h; } Bounds;
typedef struct {
    uint32_t kind,flags;
    Point position;
    Bounds bounds;
    float opacity;
    unsigned hidden;
} Model;
typedef struct { void *opaque[2]; Model *model; void *tail[3]; } Layer;
typedef struct {
    char reserved[116];
    unsigned lock;
    unsigned *depth;
    unsigned char flags[8];
    unsigned nesting,locks,count,commits,failed;
    Model *children[3];
#ifdef LAB_ROOT_LAYOUT
    unsigned layout_only;
#endif
} Transaction;
_Static_assert(offsetof(Transaction,lock)==116 && offsetof(Transaction,depth)==120 &&
               offsetof(Layer,model)==16 && sizeof(Layer)==48,"QuartzCore layout");
static Transaction tx;
Transaction *lab_ca_current;
char lab_ca_mutex;
extern void lab_ca_begin(void),lab_ca_commit(void);
extern void lab_ca_add(Layer *,void *,Layer *),lab_ca_alpha(Layer *,void *,float);
extern void lab_ca_hidden(Layer *,void *,unsigned),lab_ca_position(Layer *,void *,Point);
extern void lab_ca_bounds(Layer *,void *,Bounds);

#define MODEL_CHECK(expr) do { if(!(expr)) tx.failed=__LINE__; } while(0)
void lab_ca_unexpected(void) { __builtin_trap(); }
void lab_ca_push(Transaction *t,unsigned flags,unsigned options) {
    MODEL_CHECK(t==&tx && !flags && !options && !tx.nesting);
    tx.nesting=1;
}
void lab_ca_lock(void *key) {
    MODEL_CHECK(key==&lab_ca_mutex && tx.lock==1 && tx.nesting==1);
    tx.locks++;
}
void lab_ca_append(Model *parent,Transaction *t,Layer *child,int64_t index) {
    MODEL_CHECK(t==&tx && !parent->kind && index==-1 && tx.lock==1 &&
                tx.count<3 && child->model->kind==tx.count+1);
    if(!tx.failed) tx.children[tx.count++]=child->model;
}
void lab_ca_unlock(Transaction *t) {
    MODEL_CHECK(t==&tx && tx.lock==1);
    tx.lock=0;
}
void lab_ca_store_alpha(Model *m,unsigned key,unsigned type,const float *value) {
    MODEL_CHECK(key==571 && type==17 && *value>=0 && *value<=1 && tx.nesting);
    m->opacity=*value;
}
void lab_ca_store_position(Model *m,const Point *p,unsigned notify) {
    MODEL_CHECK(notify==1 && tx.nesting);
    m->position=*p;
}
void lab_ca_store_bounds(Model *m,const Bounds *b,unsigned notify) {
    MODEL_CHECK(notify==1 && b->w>0 && b->h>0 && tx.nesting);
    m->bounds=*b;
}
void lab_ca_store_hidden(Model *m,unsigned key,unsigned type,unsigned mask,unsigned value) {
    MODEL_CHECK(key==307 && type==39 && mask==133 && tx.nesting);
    m->hidden=value;
}
void lab_ca_flush(Transaction *t) {
    unsigned expected=3;
#ifdef LAB_ROOT_LAYOUT
    if(tx.layout_only) expected=0;
#endif
    MODEL_CHECK(t==&tx && !tx.lock && tx.count==expected && tx.locks==expected && tx.nesting==1);
    tx.nesting=0;
    tx.commits++;
}
unsigned lab_ca_pending(void) { return 0; }

// Rounded backdrop, glyph plate and a moving indicator. Use integer
// source-over on an opaque destination, clipping to the window and layer.
static uint32_t sample(unsigned x,unsigned y,uint32_t dst) {
    static const unsigned char label[6][7]={
        {16,16,16,16,16,16,31},{14,17,17,31,17,17,17},{17,17,10,4,4,4,4},
        {31,16,16,30,16,16,31},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30}};
    for(unsigned i=0;i<tx.count;i++) {
        Model *m=tx.children[i];
        int w=m->bounds.w,h=m->bounds.h;
        int u=(int)x-(int)m->position.x+w/2,v=(int)y-(int)m->position.y+h/2;
        if(m->hidden || u<0 || v<0 || u>=w || v>=h) continue;
        unsigned color;
        if(m->kind==1) {
            int a=(u<w/2?u:w-1-u),b=(v<h/2?v:h-1-v);
            a=a<54?54-a:0; b=b<54?54-b:0;
            if(a*a+b*b>54*54) continue;
            color=0x132040;
        } else if(m->kind==2) {
            int col=u/7,row=v/7;
            if(col>=36 || row>=7 || !(label[col/6][row]&(16>>(col%6)))) continue;
            color=0xfff1d9;
        } else {
            int dx=u-w/2,dy=v-h/2;
            if(dx*dx+dy*dy>18*18) continue;
            color=0x75e9ca;
        }
        dst=mix_color(dst,color,(int)(m->opacity*256));
    }
    return dst;
}
int lab_compose(unsigned step,unsigned orientation,uint32_t *pixels) {
    DISPLAY(step<2 && orientation>=1 && orientation<=4);
    int w=orientation>2?HEIGHT:WIDTH,h=orientation>2?WIDTH:HEIGHT;
    int x=w/2,y=h*2/3;
    lab_ca_current=&tx;
    tx=(Transaction){.depth=&tx.nesting};
    Model models[4]={0};
    Layer layers[4]={0};
    for(unsigned i=0;i<4;i++) {
        models[i].kind=i;
        layers[i].model=&models[i];
    }
    lab_ca_begin();
    lab_ca_add(layers,NULL,NULL);
    const Point pos[]={{x,y},{x+34,y},{x-150+(int)step*8,y}};
    const Bounds sizes[]={{0,0,430,110},{0,0,252,50},{0,0,40,40}};
    for(unsigned i=0;i<3;i++) {
        Layer *child=&layers[i+1];
        lab_ca_bounds(child,NULL,sizes[i]);
        lab_ca_position(child,NULL,pos[i]);
        lab_ca_alpha(child,NULL,i==0?0.75f:1.0f);
        lab_ca_hidden(child,NULL,i==2 && !step);
        lab_ca_add(layers,NULL,child);
    }
    lab_ca_commit();
    if(tx.failed) { say("Layer invariant "); say_number(tx.failed); say("\n"); }
    DISPLAY(!tx.failed && tx.commits==1 && !tx.nesting && tx.count==3);
    uint32_t base=0xffabc0e0,shade=mix_color(base,0x132040,192);
    DISPLAY(sample(x-216,y,base)==base && sample(x-210,y-49,base)==base);
    DISPLAY(sample(x,y-40,base)==shade && sample(x-92,y-25,base)==0xfffff1d9);
    DISPLAY(sample(x-142,y,base)==(step?0xff75e9ca:shade));
    if(pixels) {
        DISPLAY(w==WIDTH && h==HEIGHT && orientation==1);
        for(int v=y-55;v<y+55;v++) for(int u=x-215;u<x+215;u++) {
            uint32_t *p=&pixels[v*WIDTH+u];
            *p=sample(u,v,*p);
        }
    }
    return 1;
}
#undef MODEL_CHECK
