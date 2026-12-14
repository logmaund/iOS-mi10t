// Read configuration as data only. No service names or paths are invoked.
#include "../mach/guest.h"
#include "../plist/plist.h"
#include "../bplist/binary.h"
#include "paths.h"

static long open_read(const char *path) {
    return syscall6(SYS_open,(long)path,0,0,0,0,0);
}
static void close_file(long fd) {
    if(syscall6(SYS_close,fd,0,0,0,0,0)) finish(21);
}
static void read_exact(long fd,void *buf,unsigned size) {
    uint8_t *p=buf;
    while(size) {
        long got=syscall6(SYS_read,fd,(long)p,size,0,0,0);
        if(got<=0 || got>size) finish(22);
        p+=got;
        size-=got;
    }
}
static void arm64(const char *path,unsigned type) {
    uint32_t h[4];
    long fd=open_read(path);
    if(fd<0) finish(23);
    read_exact(fd,h,sizeof(h));
    close_file(fd);
    if(h[0]!=0xfeedfacf || h[1]!=0x100000c || h[2]!=0 || h[3]!=type) finish(24);
}
static void count_line(const char *title,unsigned n) {
    char line[96];
    unsigned at=0;
    while(title[at]) { line[at]=title[at]; at++; }
    for(unsigned div=1000;div;div/=10) line[at++]='0'+(n/div)%10;
    line[at++]='\n';
    log_line(line,at);
}
static void group(long fd,unsigned expected) {
    unsigned count,xml=0,binary=0,opened=0,labels=0,accepted=0;
    unsigned oversized=0;
    Job controls[3];
    read_exact(fd,&count,4);
    if(count!=expected) finish(25);
    for(unsigned i=0;i<count;i++) {
        char label[128],path[256];
        unsigned h[3];
        uint8_t blob[2048];
        read_exact(fd,h,sizeof(h));
        if(!h[0] || h[0]>sizeof(label) || !h[1] || h[1]>sizeof(path) ||
           h[2]<8 || h[2]>262144) finish(26);
        read_exact(fd,label,h[0]);
        read_exact(fd,path,h[1]);
        if(label[h[0]-1] || path[h[1]-1]) finish(27);
        unsigned n=h[2];
        read_exact(fd,blob,n>sizeof(blob)?sizeof(blob):n);
        int is_binary=equal_bytes(blob,"bplist00",8);
        if(is_binary) binary++;
        else if(equal_bytes(blob,"<?xml",5)) xml++;
        else finish(28);
        if(n>sizeof(blob)) {
            // Both existing service managers have a 2048-byte input ceiling.
            oversized++;
            n-=sizeof(blob);
            while(n) {
                unsigned size=n>sizeof(blob)?sizeof(blob):n;
                read_exact(fd,blob,size);
                n-=size;
            }
            continue;
        }
        if(is_binary) {
            Document d;
            Policy policy;
            if(open_binary(&d,blob,n)) {
                opened++;
                Object root=object(&d,d.root);
                if(string_is(field(&d,root,"Label"),label)) labels++;
            }
            accepted+=parse_policy(blob,n,label,path,&policy);
        } else {
            Job temp;
            Job *j=(expected==5 && i<3)?&controls[i]:&temp;
            int valid=parse_job((const char *)blob,n,j);
            if(expected==5) {
                if(i>=3 || !valid || !identical(j->label,label) || !identical(j->program,path))
                    finish(32);
                for(unsigned k=0;k<i;k++) if(!distinct(j,&controls[k])) finish(33);
            }
            accepted+=valid;
        }
    }
    count_line("IPC XML ",xml);
    count_line("IPC binary ",binary);
    count_line("IPC oversized ",oversized);
    count_line("IPC binary opened ",opened);
    count_line("IPC binary label ",labels);
    count_line("IPC accepted ",accepted);
}
__attribute__((noreturn)) void probe(void) {
    arm64("/sbin/launchd",2);
    arm64("/usr/lib/dyld",7);
    arm64("/usr/lib/libClasses.dylib",6);
    LOG("ARM64 init interpreter library");
    for(unsigned i=0;i<sizeof(paths)/sizeof(*paths);i++)
        if(open_read(paths[i])!=-2) finish(29);
    count_line("IPC missing paths ",sizeof(paths)/sizeof(*paths));
    long fd=open_read("/usr/lib/catalog.dat");
    if(fd<0) finish(30);
    LOG("standalone");
    group(fd,659);
    LOG("index");
    group(fd,729);
    LOG("controls");
    group(fd,5);
    char end;
    if(syscall6(SYS_read,fd,(long)&end,1,0,0,0)!=0) finish(31);
    close_file(fd);
    finish(0);
}
