// Daybreak is the project's own local UI. The guest owns both state and pixels.
typedef struct { unsigned focus, open, row, tasks, tally, night, frame; } Home;
static void home_round(uint32_t *p,int x,int y,int w,int h,int r,unsigned rgb) {
    box(p,x+r,y,w-2*r,h,rgb);
    box(p,x,y+r,w,h-2*r,rgb);
    for(int i=0;i<4;i++) disc(p,x+((i&1)?w-r-1:r),y+((i&2)?h-r-1:r),r,rgb);
}
static void home_text(uint32_t *p,int cx,int y,const char *s,int size,unsigned rgb) {
    int width=((int)strlen(s)*6-1)*size;
    letters(p,cx-width/2,y,s,size,rgb);
}
static void home_number(uint32_t *p,unsigned value) {
    static const unsigned char digits[10][7]={
        {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},
        {2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},
        {14,17,17,14,17,17,14},{14,17,17,15,1,1,14}
    };
    for(int i=2;i>=0;i--,value/=10)
        for(int y=0;y<7;y++) for(int x=0;x<5;x++)
            if(digits[value%10][y]&(16>>x)) box(p,307+i*180+x*30,862+y*30,30,30,0xffedc4);
}
static void home_tick(uint32_t *p,int x,int y,unsigned c) {
    for(int j=0;j<8;j++) {
        if(j<3) box(p,x+9*j,y+9*j,14,14,c);
        else box(p,x+9*j,y+9*(6-j),14,14,c);
    }
}
static void home_icon(uint32_t *p,int x,int y,unsigned app,unsigned selected) {
    const unsigned colors[]={0x70e3cc,0xffab7d,0xbdabff,0x81c1ff};
    unsigned ink=0x132143;
    if(selected) {
        home_round(p,x-117,y-117,234,234,65,0xfff5d5);
        home_round(p,x-106,y-106,212,212,55,0x151b39);
    }
    home_round(p,x-94,y-94,188,188,45,colors[app]);
    switch(app) {
    case 0:
        home_round(p,x-48,y-58,96,116,16,ink);
        home_tick(p,x-36,y-8,colors[app]);
        break;
    case 1:
        for(int i=0;i<3;i++) home_round(p,x-55+i*43,y+5-i*26,25,54+i*26,8,ink);
        break;
    case 2:
        disc(p,x,y,57,ink);
        disc(p,x+22,y-20,46,colors[app]);
        box(p,x+29,y-53,10,40,ink);
        box(p,x+14,y-38,40,10,ink);
        break;
    case 3:
        disc(p,x,y,59,ink);
        disc(p,x,y-29,10,colors[app]);
        box(p,x-9,y-9,18,49,colors[app]);
        break;
    }
}
static void home_paint(uint32_t *p,const Home *s) {
    static const char titles[][20]={"TASKS","TALLY","THEME","ABOUT"};
    const unsigned cream=0xfff1d9,mint=0x75e9ca,ink=0x111c3a,muted=0xb5bee7;
    landscape(p);
    if(s->night) for(unsigned i=0;i<WIDTH*HEIGHT;i++) {
        unsigned c=p[i];
        p[i]=0xff000000|((c&0xfe0000)>>1)|((c&0xff00)>>1&0xff00)|((c&255)*3/4+48);
    }
    letters(p,78,90,"DARWIN",7,cream);
    disc(p,818,114,12,mint);
    letters(p,860,94,"LOCAL",6,mint);
    if(!s->open) {
        home_text(p,562,368,"DAYBREAK",19,cream);
        home_text(p,562,570,"HOME",8,cream);
        home_round(p,36,1628,1053,612,80,ink);
        for(unsigned i=0;i<4;i++) {
            int x=186+251*i;
            home_icon(p,x,1812,i,s->focus==i);
            home_text(p,x,1972,titles[i],5,s->focus==i?cream:muted);
        }
        box(p,108,2065,909,3,0x334165);
        static const char hints[][20]={"OPEN CHECKLIST","OPEN COUNTER","CHANGE COLORS","VIEW SYSTEM"};
        home_text(p,562,2124,hints[s->focus],7,mint);
    } else {
        home_round(p,54,350,1017,1750,78,ink);
        home_icon(p,562,537,s->focus,0);
        home_text(p,562,706,titles[s->focus],11,cream);
        switch(s->focus) {
        case 0: {
            static const char items[][20]={"EXPLORE HOME","TRY THE TALLY","PICK A THEME"};
            for(unsigned i=0;i<3;i++) {
                int y=906+214*i;
                home_round(p,116,y,893,175,32,s->row==i?0x394772:0x1c2c50);
                home_round(p,161,y+44,88,88,18,mint);
                if(s->tasks&(1u<<i)) home_tick(p,168,y+80,ink);
                else home_round(p,171,y+54,68,68,10,ink);
                letters(p,296,y+66,items[i],7,cream);
            }
            home_text(p,562,1794,"ENTER TO TOGGLE",7,mint);
            break;
        }
        case 1:
            home_number(p,s->tally);
            for(int i=0;i<2;i++) {
                int x=350+i*424;
                home_round(p,x-175,1270,350,255,58,i?mint:0xffab7d);
                box(p,x-68,1386,136,22,ink);
                if(i) box(p,x-11,1329,22,136,ink);
            }
            home_text(p,562,1794,"ENTER TO ADD",7,mint);
            break;
        case 2:
            home_text(p,562,1060,s->night?"MIDNIGHT":"SUNSET",12,s->night?0xbdabff:0xffab7d);
            home_round(p,250,1270,625,220,74,0x344472);
            disc(p,s->night?745:378,1380,80,mint);
            home_text(p,562,1794,"ENTER TO SWITCH",7,mint);
            break;
        case 3:
            home_text(p,562,992,"DARWIN ON ARM",8,mint);
            home_text(p,562,1160,"XNU IN QEMU",8,cream);
            home_text(p,562,1328,"LOCAL SERVICES",7,muted);
            home_text(p,562,1496,"SIMULATED UI",7,muted);
            break;
        }
        home_text(p,562,2208,"BACK TO HOME",6,cream);
    }
    home_round(p,388,2330,349,18,8,cream);
}
static int home_input(Home *s,char key) {
    if(key=='h') s->open=0;
    else if(!s->open) {
        if(key=='a'||key=='w') s->focus=(s->focus+3)%4;
        else if(key=='d'||key=='s') s->focus=(s->focus+1)%4;
        else if(key=='e') s->open=1;
        else if(key>='1'&&key<='4') { s->focus=key-'1'; s->open=1; }
    } else if(s->focus==0) {
        if(key=='w'||key=='a') s->row=(s->row+2)%3;
        if(key=='s'||key=='d') s->row=(s->row+1)%3;
        if(key>='1'&&key<='3') { s->row=key-'1'; key='e'; }
        if(key=='e') s->tasks^=1u<<s->row;
    } else if(s->focus==1) {
        if((key=='a'||key=='s')&&s->tally) s->tally--;
        if((key=='d'||key=='w'||key=='e')&&s->tally<999) s->tally++;
    } else if(s->focus==2 && key=='e') s->night^=1;
    else if(s->focus==3 && key=='e') s->open=0;
    return key!='q';
}
static int home_loop(void) {
    Home s={0};
    long fd=syscall6(SYS_open,(long)"/dev/console",2|0x20000,0,0,0,0);
    DISPLAY(fd>=0);
    for(;;) {
        home_paint(panel.pixels,&s);
        DISPLAY(window_swap());
        say("DAYBREAK frame "); say_number(s.frame++);
        say(" focus "); say_number(s.focus); say(" open "); say_number(s.open);
        say(" row "); say_number(s.row); say(" tasks "); say_number(s.tasks);
        say(" tally "); say_number(s.tally); say(" night "); say_number(s.night); say("\n");
        char line[16];
        long n=syscall6(SYS_read,fd,(long)line,sizeof(line),0,0,0);
        DISPLAY(n>0 && n<=(long)sizeof(line));
        if(!home_input(&s,line[0])) break;
    }
    DISPLAY(!syscall6(SYS_close,fd,0,0,0,0,0));
    say("DAYBREAK closed\n");
    return 1;
}
