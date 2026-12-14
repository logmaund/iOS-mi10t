// The final byte of the writable range borders a PROT_NONE page.
#include "init.h"
#include "byte_strings.h"
#include <limits.h>
#include <errno.h>
extern void free(void *);
static __attribute__((noreturn)) void strings_failure(int line) {
    say("LIBKERNEL strings failure "); say_number(line); say("\n");
    syscall6(SYS_exit,239,0,0,0,0,0);
    __builtin_unreachable();
}
#define REQUIRE(x) do { if(!(x)) strings_failure(__LINE__); } while(0)

static void memory_checks(unsigned char *start,unsigned char *end) {
    unsigned char buf[96],expected[96];
    for(size_t from=0;from<16;from++)
        for(size_t to=0;to<16;to++)
            for(size_t n=0;n<=64;n++) {
                for(size_t i=0;i<96;i++) buf[i]=expected[i]=(unsigned char)(i*37);
                for(size_t i=0;i<n;i++) expected[to+i]=(unsigned char)((from+i)*37);
                REQUIRE(memmove(buf+to,buf+from,n)==buf+to && !memcmp(buf,expected,96));
            }
    REQUIRE(memset(start,0x1ff,65)==start && start[64]==255);
    REQUIRE(memcpy(end-65,start,65)==end-65 && !memcmp(start,end-65,65));
    end[-1]=0;
    REQUIRE(memcmp(start,end-65,65)>0 && memcmp(end-65,start,65)<0);
    REQUIRE(memchr(end-65,256,65)==end-1 && memchr(end-65,-1,65)==end-65);
    REQUIRE(!memchr(end-65,1,65) && !memchr(end,0,0));
    REQUIRE(!memcmp(start,end,0) && memmove(end,start,0)==end && memset(end,0,0)==end);
}

static void string_checks(char *end) {
    char *s=end-7;
    REQUIRE(strcpy(s,"abcabc")==s && strlen(s)==6 && strnlen(s,99)==6);
    REQUIRE(strchr(s,'b')==s+1 && strrchr(s,'b')==s+4 &&
            strchr(s,0)==end-1 && strrchr(s,0)==end-1 && !strrchr(s,'z'));
    REQUIRE(strstr(s,"cab")==s+2 && !strstr(s,"abcabcx") && strnstr(s,"",0)==s);
    REQUIRE(!strnstr(s,"cab",4) && strnstr(s,"cab",5)==s+2);
    REQUIRE(strcmp("\200","\177")>0 && strncmp("a","aa",2)<0 && !strncmp(s,"abc",3));
    char *copy=strdup(s);
    REQUIRE(copy && copy!=s && !strcmp(copy,s));
    s[6]='d'; // Seven bytes available with no terminator.
    REQUIRE(strnlen(s,7)==7 && strnlen(end,0)==0 && !strncmp(s,"abcabcd",7));
    REQUIRE(strnstr(s,"abcd",7)==s+3 && !strnstr(s,"x",7));
    char *short_copy=strndup(s,7);
    REQUIRE(short_copy && !strcmp(copy,"abcabc") && !strcmp(short_copy,"abcabcd"));
    free(short_copy);
    free(copy);
    REQUIRE(strlcat(s,"xyz",7)==10 && s[6]=='d');
    REQUIRE(strlcpy(end,"abc",0)==3 && strlcat(end,"abc",0)==3);
    REQUIRE(strlcpy(s,"1234567",7)==7 && !strcmp(s,"123456"));
    REQUIRE(__strlcpy_chk(s,"x",7,7)==1 && strlcat(s,"yz",7)==3 && !strcmp(s,"xyz"));
    REQUIRE(strlcat(s,"12345",7)==8 && !strcmp(s,"xyz123"));
    REQUIRE(strncpy(s,"ok",7)==s && !memcmp(s,"ok\0\0\0\0",7));
    REQUIRE(strncpy(s,"abcdefghi",7)==s && !memcmp(s,"abcdefg",7));
    char text[]=",a::b,",*p=text;
    REQUIRE(!strcmp(strsep(&p,",:"),"") && !strcmp(strsep(&p,",:"),"a") &&
            !strcmp(strsep(&p,",:"),"") && !strcmp(strsep(&p,",:"),"b") &&
            !strcmp(strsep(&p,",:"),"") && !p && !strsep(&p,",:"));
}

static void parse(const char *s,int base,long long value,size_t stop,int error) {
    char *end=NULL;
    *__error()=57;
    REQUIRE(strtol(s,&end,base)==value && end==s+stop && *__error()==error);
    *__error()=57;
    REQUIRE(strtoll(s,&end,base)==value && end==s+stop && *__error()==error);
}
void run_byte_strings(void) {
    enum { page=16384 };
    long base=syscall6(197,0,3*page,0,0x1002,-1,0);
    REQUIRE(base>0 && !syscall6(74,base+page,page,3,0,0,0));
    memory_checks((unsigned char *)(base+page),(unsigned char *)(base+2*page));
    string_checks((char *)(base+2*page));
    REQUIRE(!syscall6(73,base,3*page,0,0,0,0));
    parse(" \t-0x2Az",0,-42,7,57);
    parse("0779",0,63,3,57);
    parse("0x",16,0,1,57);
    parse("0b10",0,0,1,57);
    parse("Zz!",36,1295,2,57);
    parse("-9223372036854775808",10,LLONG_MIN,20,57);
    parse("9223372036854775807",10,LLONG_MAX,19,57);
    parse("922337203685477580890!",10,LLONG_MAX,21,ERANGE);
    parse("-9223372036854775809",10,LLONG_MIN,20,ERANGE);
    parse(" -",10,0,0,EINVAL);
    parse("1",37,0,0,EINVAL);
    *__error()=57;
    REQUIRE(!strcmp(strerror(EINVAL),"Invalid argument") && !strcmp(strerror(ERANGE),"Result too large"));
    REQUIRE(!strcmp(strerror(INT_MIN),"Unknown error: -2147483648") && *__error()==57);
}
