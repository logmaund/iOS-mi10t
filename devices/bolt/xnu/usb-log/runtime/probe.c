// A regular C entry point. The runtime owns startup, memory and Darwin syscalls.
#include "bolt.h"
int main(int argc,char **argv) {
    if(argc!=2 || !argv || argv[argc] || strcmp(argv[0],"/bin/bolt-c")) return 11;
    if(getpid()<=1 || getppid()!=1) return 12;
    char os[32]={0};
    size_t size=sizeof os;
    if(sysctlbyname("kern.ostype",os,&size,NULL,0) || strcmp(os,"Darwin")) return 13;
    uint64_t page=0;
    size=sizeof page;
    if(sysctlbyname("hw.pagesize",&page,&size,NULL,0) || page!=16384) return 14;
    if(calloc(SIZE_MAX,2)!=NULL || errno!=12) return 15;
    char *s=calloc(1,32);
    if(!s || ((uintptr_t)s&15) || s[0] || s[31]) return 16;
    memset(s,'x',32);
    char *buf=realloc(s,2*page+1);
    if(!buf || buf[0]!='x' || buf[31]!='x' || ((uintptr_t)buf&15)) return 17;
    buf[2*page]='z';
    int fd=open(argv[1],O_RDONLY);
    if(fd<0) return errno==2?18:19;
    size_t n=0;
    while(n<128) {
        ssize_t got=read(fd,buf+n,7);
        if(got<0) return 20;
        if(!got) break;
        n+=(size_t)got;
    }
    if(close(fd) || buf[2*page]!='z') return 21;
    buf[n]=0;
    if(n!=strlen(buf) || strcmp(buf,"iPhone13,1 27.0.1 24A446")) return 22;
    const char prefix[]="BOLT10 Darwin C OK | page 16384 | target ";
    char message[192];
    memcpy(message,prefix,sizeof prefix-1);
    memcpy(message+sizeof prefix-1,buf,n+1);
    free(buf);
    if(puts(message)<0) return 23;
    return 0;
}
