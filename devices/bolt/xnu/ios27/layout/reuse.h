// Private protocol between the QEMU supervisor and each exec'd interpreter.
#pragma once
#include "init.h"
enum { CONTROL=30, REPORT=31, REGION_COUNT=103, CLIENT_RESULT=57 };
#define CACHE_HINT 0x800000000ULL
typedef struct {
    uint64_t address,length,offset,inode;
    uint32_t device,file;
} Backing;
typedef struct {
    uint64_t pid;
    Backing maps[REGION_COUNT];
} Snapshot;

static int fd_transfer(int fd,void *buffer,unsigned length,int writing) {
    unsigned char *p=buffer;
    while(length) {
        long n=syscall6(writing?SYS_write:SYS_read,fd,(long)p,length,0,0,0);
        if(n<=0 || (unsigned long)n>length) return 0;
        p+=n;
        length-=n;
    }
    return 1;
}
