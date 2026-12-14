// Mac-only differential test. The generated prefix header renames the
// guest definitions so the reference calls resolve to Darwin's libc.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <unistd.h>
#include <sys/wait.h>
#include "byte_strings.h"
static _Thread_local char local_error[48];
char *lab_error_buffer(void) { return local_error; }
#include "string_prefix.inc"
#include "byte_strings.c"
#include "string_unprefix.inc"

#define REQUIRE(x) do { if(!(x)) { fprintf(stderr,"strings check %d: %s\n",__LINE__,#x); exit(1); } } while(0)
static int signum(int x) { return (x>0)-(x<0); }
static void trapped(int sig) { (void)sig; _exit(73); }
static void checked_copy(void) {
    pid_t pid=fork();
    REQUIRE(pid>=0);
    if(!pid) {
        signal(SIGTRAP,trapped);
        signal(SIGILL,trapped);
        char dst[4];
        guest___strlcpy_chk(dst,"x",5,sizeof(dst));
        _exit(1);
    }
    int status;
    REQUIRE(waitpid(pid,&status,0)==pid && WIFEXITED(status) && WEXITSTATUS(status)==73);
}
static void numbers(void) {
    static const char *cases[]={""," +","0","0x","0Xg","-0xFz","0b101","09","-1","z!",
        " \r\t\v\f\n+1234a","9223372036854775807","-9223372036854775808",
        "9223372036854775808!","-9223372036854775809!", "123456789012345678901234567890123456789",
        "Zabcdefghijklmnopqrstuvwxyz0123456789","\377\001"};
    for(unsigned i=0;i<sizeof(cases)/sizeof(*cases);i++) for(int base=-1;base<=37;base++) {
        const char *s=cases[i];
        char *p=NULL,*q=NULL;
        errno=0;
        long long a=strtoll(s,&p,base);
        int expected=errno;
        errno=0;
        long long b=guest_strtoll(s,&q,base);
        REQUIRE(p==q && a==b && expected==errno);
        errno=0;
        a=strtol(s,&p,base);
        expected=errno;
        errno=0;
        b=guest_strtol(s,&q,base);
        REQUIRE(p==q && a==b && expected==errno);
    }
}
static unsigned seed=147;
static unsigned sample(void) {
    seed=1664525u*seed+1013904223u;
    return seed>>8;
}
static void compare_bytes(void) {
    for(unsigned round=0;round<4096;round++) {
        char s[128],t[128],a[128],b[128];
        for(unsigned i=0;i<128;i++) {
            s[i]=(char)sample();
            t[i]=(char)sample();
        }
        s[sample()%128]=t[sample()%128]=s[127]=t[127]=0;
        size_t n=sample()%129;
        int c=(int)(sample()%1025)-512;
        REQUIRE(guest_memchr(s,c,n)==memchr(s,c,n));
        REQUIRE(signum(guest_memcmp(s,t,n))==signum(memcmp(s,t,n)));
        REQUIRE(guest_strlen(s)==strlen(s) && guest_strnlen(s,n)==strnlen(s,n));
        REQUIRE(guest_strchr(s,c)==strchr(s,c) && guest_strrchr(s,c)==strrchr(s,c));
        REQUIRE(signum(guest_strcmp(s,t))==signum(strcmp(s,t)));
        REQUIRE(signum(guest_strncmp(s,t,n))==signum(strncmp(s,t,n)));
        const char *needle=round%2?t:s+(sample()%(strlen(s)+1));
        REQUIRE(guest_strnstr(s,needle,n)==strnstr(s,needle,n));
        REQUIRE(guest_strstr(s,needle)==strstr(s,needle));
        memcpy(a,t,128);
        REQUIRE(guest_memcpy(b,t,128)==b && !memcmp(a,b,128));
        size_t i=sample()%(129-n),j=sample()%(129-n);
        memmove(a+i,a+j,n);
        REQUIRE(guest_memmove(b+i,b+j,n)==b+i && !memcmp(a,b,128));
        memset(a,c,n);
        REQUIRE(guest_memset(b,c,n)==b && !memcmp(a,b,128));
        REQUIRE(guest_strlcpy(b,s,n)==strlcpy(a,s,n) && !memcmp(a,b,128));
        REQUIRE(guest___strlcpy_chk(b,t,n,128)==strlcpy(a,t,n) && !memcmp(a,b,128));
        REQUIRE(guest_strlcat(b,s,n)==strlcat(a,s,n) && !memcmp(a,b,128));
        strncpy(a,s,n);
        REQUIRE(guest_strncpy(b,s,n)==b && !memcmp(a,b,128));
        strcpy(a,s);
        REQUIRE(guest_strcpy(b,s)==b && !memcmp(a,b,128));
        char *p=a,*q=b;
        while(p) {
            char *left=strsep(&p,t),*right=guest_strsep(&q,t);
            REQUIRE(right && !strcmp(left,right) && !!p==!!q);
        }
        REQUIRE(!guest_strsep(&q,t));
        char *full=guest_strdup(s),*part=guest_strndup(s,n);
        REQUIRE(full && part && !strcmp(full,s) && strlen(part)==strnlen(s,n) && !strncmp(part,s,n));
        free(full);
        free(part);
    }
}
int main(void) {
    checked_copy();
    numbers();
    compare_bytes();
    for(int i=-3;i<=110;i++) REQUIRE(!strcmp(guest_strerror(i),strerror(i)));
    puts("PASS Darwin comparison, 4096 byte cases, 1404 integer conversions and checked-copy trap");
    return 0;
}
