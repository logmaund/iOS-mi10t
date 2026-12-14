// Run the guest decoder against a copy of one project library on the Mac.
// Report the actual changed slots to the independent Mach-O inspectors.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef unsigned char byte;
enum { PAGE=16384 };
typedef struct { unsigned bytes,crc; } ClassFile;
typedef struct { uint32_t cmd,size,rebase,rebases; } Info;
#include "class_layout.h"
#include "rebases.h"

int main(int argc,char **argv) {
    if(argc!=2) return 1;
    FILE *f=fopen(argv[1],"rb");
    if(!f) return 2;
    byte *data=malloc(5*PAGE),*copy=malloc(5*PAGE);
    if(!data || !copy) return 3;
    size_t n=fread(data,1,5*PAGE,f);
    fclose(f);
    if(n!=files[0].bytes || n<=4*PAGE) return 4;
    Info info;
    memcpy(&info,data+CLASS_INFO,sizeof(info));
    if(info.rebase!=4*PAGE || !info.rebases || info.rebases>n-info.rebase) return 5;
    memcpy(copy,data,n);
    if(!relocate_classes(copy,&info)) return 6;
    if(memcmp(data,copy,2*PAGE) || memcmp(data+4*PAGE,copy+4*PAGE,n-4*PAGE)) return 7;
    for(unsigned site=2*PAGE;site<4*PAGE;site+=8) {
        uint64_t old,value;
        memcpy(&old,data+site,8);
        memcpy(&value,copy+site,8);
        if(value!=old) {
            if(value!=old+(uintptr_t)copy) return 8;
            printf("%u\n",site);
        }
    }
    // A truncated pointer stream and an unsupported type must not pass.
    memcpy(copy,data,n);
    Info short_info=info;
    short_info.rebases/=2;
    if(relocate_classes(copy,&short_info)) return 9;
    memcpy(copy,data,n);
    copy[info.rebase]=0;
    if(relocate_classes(copy,&info)) return 10;
    free(data);
    free(copy);
    return 0;
}
