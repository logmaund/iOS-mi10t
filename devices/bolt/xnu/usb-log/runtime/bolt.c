#include "bolt.h"
#include "init.h"
enum { SYS_getppid_bolt=39, SYS_unmap=73, SYS_map=197,
       EINTR_bolt=4, ENOMEM_bolt=12, EINVAL_bolt=22 };
int errno;
static long result(long n) {
    if(n>=0) return n;
    errno=(int)-n;
    return -1;
}
int getpid(void) { return (int)result(syscall6(SYS_getpid,0,0,0,0,0,0)); }
int getppid(void) { return (int)result(syscall6(SYS_getppid_bolt,0,0,0,0,0,0)); }
int open(const char *path,int flags,...) {
    if(flags!=O_RDONLY) return (int)result(-EINVAL_bolt);
    return (int)result(syscall6(SYS_open,(long)path,flags,0,0,0,0));
}
int close(int fd) { return (int)result(syscall6(SYS_close,fd,0,0,0,0,0)); }
ssize_t read(int fd,void *buf,size_t n) {
    return result(syscall6(SYS_read,fd,(long)buf,n,0,0,0));
}
ssize_t write(int fd,const void *buf,size_t n) {
    return result(syscall6(SYS_write,fd,(long)buf,n,0,0,0));
}
int sysctlbyname(const char *name,void *value,size_t *len,void *newval,size_t newlen) {
    if(newval || newlen) return (int)result(-EINVAL_bolt);
    return (int)result(syscall6(SYS_sysctlbyname,(long)name,strlen(name),(long)value,(long)len,0,0));
}
size_t strlen(const char *s) {
    const char *p=s;
    while(*p) ++p;
    return (size_t)(p-s);
}
int strcmp(const char *a,const char *b) {
    while(*a && *a==*b) { ++a; ++b; }
    return (unsigned char)*a-(unsigned char)*b;
}
void *memcpy(void *dest,const void *src,size_t n) {
    unsigned char *p=dest;
    const unsigned char *q=src;
    for(size_t i=0;i<n;i++) p[i]=q[i];
    return dest;
}
void *memset(void *dest,int value,size_t n) {
    unsigned char *p=dest;
    for(size_t i=0;i<n;i++) p[i]=(unsigned char)value;
    return dest;
}
// One anonymous, private read/write mapping per allocation. Keep 16-byte alignment.
typedef struct { size_t n,pad; } Block;
void *malloc(size_t n) {
    if(n>INTPTR_MAX-sizeof(Block)) { errno=ENOMEM_bolt; return NULL; }
    long address=syscall6(SYS_map,0,n+sizeof(Block),3,0x1002,-1,0);
    if(result(address)<0) return NULL;
    Block *block=(Block *)address;
    block->n=n;
    return block+1;
}
void free(void *p) {
    if(!p) return;
    Block *block=(Block *)p-1;
    syscall6(SYS_unmap,(long)block,block->n+sizeof(Block),0,0,0,0);
}
void *calloc(size_t count,size_t size) {
    if(count && size>SIZE_MAX/count) { errno=ENOMEM_bolt; return NULL; }
    return malloc(count*size); // Anonymous XNU mappings start zeroed.
}
void *realloc(void *p,size_t n) {
    if(!p) return malloc(n);
    if(!n) { free(p); return NULL; }
    size_t old=((Block *)p)[-1].n;
    void *q=malloc(n);
    if(q) { memcpy(q,p,old<n?old:n); free(p); }
    return q;
}
int puts(const char *text) {
    size_t n=strlen(text);
    char *line=malloc(n+1);
    if(!line) return -1;
    memcpy(line,text,n);
    line[n]='\n';
    size_t pos=0;
    while(pos<=n) {
        ssize_t wrote=write(1,line+pos,n+1-pos);
        if(wrote<0 && errno==EINTR_bolt) continue;
        if(wrote<=0) { free(line); return -1; }
        pos+=(size_t)wrote;
    }
    free(line);
    return 0;
}
