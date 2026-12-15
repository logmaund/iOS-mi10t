// A deterministic pixel-art window. The first event draws the composition.
// The second event repaints only the status band and adds its second light.
enum { WIDTH=1125, HEIGHT=2436 };
static unsigned mix_color(unsigned a,unsigned b,int t) {
    unsigned u=256-t;
    return 0xff000000|((((a&0xff00ff)*u+(b&0xff00ff)*t)>>8)&0xff00ff)|
        ((((a&0xff00)*u+(b&0xff00)*t)>>8)&0xff00);
}
static unsigned noise(unsigned x) {
    x^=x>>16; x*=0x7feb352du; x^=x>>15; x*=0x846ca68bu; return x^(x>>16);
}
static void box(uint32_t *p,int x,int y,int w,int h,unsigned color) {
    if(x<0) { w+=x; x=0; }
    if(y<0) { h+=y; y=0; }
    if(x+w>WIDTH) w=WIDTH-x;
    if(y+h>HEIGHT) h=HEIGHT-y;
    for(int j=0;j<h;j++) for(int i=0;i<w;i++) p[(y+j)*WIDTH+x+i]=0xff000000|color;
}
static void disc(uint32_t *p,int x,int y,int radius,unsigned color) {
    for(int dy=-radius;dy<=radius;dy++) {
        int dx=0;
        while((dx+1)*(dx+1)+dy*dy<=radius*radius) dx++;
        box(p,x-dx,y+dy,2*dx+1,1,color);
    }
}
static void letters(uint32_t *p,int left,int top,const char *s,int size,unsigned color) {
    static const unsigned char glyph[26][7]={
        {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{15,16,16,16,16,16,15},
        {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
        {15,16,16,23,17,17,15},{17,17,17,31,17,17,17},{31,4,4,4,4,4,31},
        {7,2,2,2,2,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17},{17,25,25,21,19,19,17},{14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
    };
    for(;*s;s++,left+=size*6)
        if(*s>='A' && *s<='Z') for(int y=0;y<7;y++) for(int x=0;x<5;x++)
            if(glyph[*s-'A'][y]&(16>>x)) box(p,left+x*size,top+y*size,size,size,color);
}
static void landscape(uint32_t *p) {
    const unsigned stops[]={0x0d163b,0x343573,0x9865ae,0xff9e8a,0xffdf9a,0xc16589,0x4b427d,0x172647,0x0a1733};
    for(int y=0;y<HEIGHT;y++) {
        unsigned band=y/305;
        box(p,0,y,WIDTH,1,mix_color(stops[band],stops[band+1],(y%305)*256/305));
    }
    for(unsigned i=1;i<225;i++) {
        int x=noise(i)%WIDTH,y=noise(i+700)%875;
        box(p,x,y,3,3,0xbac1fa);
        if(i%11==0) { box(p,x-6,y,15,3,0xffeede); box(p,x,y-6,3,15,0xffeede); }
    }
    disc(p,684,1028,185,0xffeeb8);
    for(int i=0;i<6;i++) box(p,473,1050+27*i,430,3+i,0xffb68f);
    // Three stepped ridges meet the lake. Reflect each at the waterline.
    const int ridges[3][9]={{908,1060,883,1012,1110,1168,1076,943,980},
                            {1030,974,1130,1065,1192,1255,1157,1090,991},
                            {1048,1165,1250,1280,1324,1340,1284,1220,1118}};
    const unsigned ink[]={0x99568b,0x593c77,0x242957};
    for(int j=0;j<3;j++) for(int x=0;x<WIDTH;x+=4) {
        int k=x/144,dx=x%144;
        int y=(ridges[j][k]*(144-dx)+ridges[j][k+1]*dx)/144+(int)(noise(x/12+j*93)%20);
        box(p,x,y,4,1360-y,ink[j]);
        box(p,x,1360,4,(1360-y)*2/3,mix_color(ink[j],0xe58598,66));
    }
    for(unsigned i=1;i<670;i++) {
        int y=noise(i+91)%598,x=noise(i+974)%WIDTH;
        if(i%3==0) x=684+(int)(noise(i)%(210+y/2))-105-y/4;
        box(p,x-20,1360+y,8+noise(i)%92,3,mix_color(i%3?0xe695aa:0xffdf9a,0x302956,y*230/600));
    }
    for(int x=0;x<WIDTH;x+=6) {
        int dx=x-562,shore=1976-dx*dx/880;
        box(p,x,shore,6,HEIGHT-shore,0x0b1835);
        if((noise(x)&3)==0) {
            int h=50+noise(x+1)%100+dx*dx/1300;
            for(int i=0;i<h;i+=6) {
                int half=i/6+(i%48)/4;
                box(p,x-half,shore-h+i,2*half+1,6,0x0b1835);
            }
        }
    }
#ifndef LAB_HOME
    letters(p,138,410,"SPRINGBOARD",13,0xfff4da);
    letters(p,314,551,"WINDOW SCENE",7,0xffd4c3);
#endif
}
static void paint_window(uint32_t *p,unsigned step) {
    if(!step) landscape(p);
    box(p,106,2072,914,4,0x34476c);
    letters(p,109,2147,"XNU",10,0xf0e7e3);
    letters(p,360,2164,"EVENTS",6,0x9cadd2);
    disc(p,898,2180,22,0x75e9ca);
    disc(p,984,2180,22,step?0x75e9ca:0x405376);
}
