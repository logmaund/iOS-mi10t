// Freestanding, byte-addressed primitives. No runtime initialization is
// required until a call needs the allocator or thread-local error storage.
#include "byte_strings.h"
#include <limits.h>
#include <errno.h>
#include "darwin_errors.inc"
extern void *malloc(size_t);
typedef unsigned char Byte;
#define API __attribute__((used,noinline))

API void *memcpy(void *dst,const void *src,size_t n) {
    Byte *d=dst;
    const Byte *s=src;
    for(size_t i=0;i<n;i++) d[i]=s[i];
    return dst;
}
API void *memmove(void *dst,const void *src,size_t n) {
    Byte *d=dst;
    const Byte *s=src;
    if(d==s || !n) return dst;
    if((uintptr_t)d-(uintptr_t)s<n) {
        while(n) { --n; d[n]=s[n]; }
    } else {
        for(size_t i=0;i<n;i++) d[i]=s[i];
    }
    return dst;
}
API void *memset(void *dst,int c,size_t n) {
    Byte *d=dst;
    for(size_t i=0;i<n;i++) d[i]=(Byte)c;
    return dst;
}
API void *memchr(const void *src,int c,size_t n) {
    const Byte *s=src;
    for(size_t i=0;i<n;i++) if(s[i]==(Byte)c) return (void *)(s+i);
    return NULL;
}
API int memcmp(const void *left,const void *right,size_t n) {
    const Byte *a=left,*b=right;
    for(size_t i=0;i<n;i++) if(a[i]!=b[i]) return a[i]-b[i];
    return 0;
}
API size_t strlen(const char *s) {
    size_t i=0;
    while(s[i]) i++;
    return i;
}
API size_t strnlen(const char *s,size_t n) {
    size_t i=0;
    while(i<n && s[i]) i++;
    return i;
}
API char *strchr(const char *s,int c) {
    do { if((Byte)*s==(Byte)c) return (char *)s; } while(*s++);
    return NULL;
}
API char *strrchr(const char *s,int c) {
    char *last=NULL;
    do { if((Byte)*s==(Byte)c) last=(char *)s; } while(*s++);
    return last;
}
API int strncmp(const char *a,const char *b,size_t n) {
    for(size_t i=0;i<n;i++) {
        int cmp=(Byte)a[i]-(Byte)b[i];
        if(cmp || !a[i]) return cmp;
    }
    return 0;
}
API int strcmp(const char *a,const char *b) { return strncmp(a,b,SIZE_MAX); }
API char *strcpy(char *d,const char *s) { return memcpy(d,s,strlen(s)+1); }
API char *strncpy(char *d,const char *s,size_t n) {
    size_t len=strnlen(s,n);
    memcpy(d,s,len);
    if(len<n) memset(d+len,0,n-len);
    return d;
}
API size_t strlcpy(char *d,const char *s,size_t n) {
    size_t len=strlen(s);
    if(n) {
        size_t copy=len<n?len:n-1;
        memcpy(d,s,copy);
        d[copy]=0;
    }
    return len;
}
API size_t __strlcpy_chk(char *d,const char *s,size_t n,size_t capacity) {
    if(n>capacity) __builtin_trap();
    return strlcpy(d,s,n);
}
API size_t strlcat(char *d,const char *s,size_t n) {
    size_t used=strnlen(d,n);
    if(used==n) return n+strlen(s);
    return used+strlcpy(d+used,s,n-used);
}
API char *strnstr(const char *hay,const char *needle,size_t n) {
    if(!*needle) return (char *)hay;
    size_t len=strlen(needle);
    if(len>n) return NULL;
    for(size_t i=0;i<=n-len && hay[i];i++)
        if(hay[i]==*needle && !strncmp(hay+i,needle,len)) return (char *)hay+i;
    return NULL;
}
API char *strstr(const char *s,const char *find) { return strnstr(s,find,SIZE_MAX); }
API char *strsep(char **cursor,const char *delims) {
    char *s=*cursor;
    if(!s) return NULL;
    for(char *p=s;*p;p++) if(strchr(delims,*p)) {
        *p=0;
        *cursor=p+1;
        return s;
    }
    *cursor=NULL;
    return s;
}
API char *strndup(const char *s,size_t n) {
    size_t len=strnlen(s,n);
    if(len==SIZE_MAX) { *__error()=ENOMEM; return NULL; }
    char *copy=malloc(len+1);
    if(copy) { memcpy(copy,s,len); copy[len]=0; }
    return copy;
}
API char *strdup(const char *s) { return strndup(s,SIZE_MAX); }

static unsigned digit(Byte c) {
    if(c>='0' && c<='9') return c-'0';
    if(c>='A' && c<='Z') return c-'A'+10;
    if(c>='a' && c<='z') return c-'a'+10;
    return 36;
}
// Darwin LP64 in the C locale. Continue scanning after saturation so
// callers get the correct end pointer even on a range error.
API long long strtoll(const char *s,char **end,int base) {
    const char *p=s;
    if(end) *end=(char *)s;
    if(base && (base<2 || base>36)) { *__error()=EINVAL; return 0; }
    while(*p==' ' || (*p>='\t' && *p<='\r')) p++;
    int neg=*p=='-';
    if(neg || *p=='+') p++;
    if((base==0 || base==16) && p[0]=='0' && (p[1]=='x'||p[1]=='X') && digit(p[2])<16) {
        p+=2;
        base=16;
    }
    if(!base) base=*p=='0'?8:10;
    uint64_t limit=(uint64_t)LLONG_MAX+neg,value=0;
    const char *start=p;
    int overflow=0;
    for(;*p;p++) {
        unsigned d=digit(*p);
        if(d>=(unsigned)base) break;
        if(value>(limit-d)/(unsigned)base) overflow=1;
        else if(!overflow) value=value*base+d;
    }
    if(p==start) { *__error()=EINVAL; return 0; }
    if(end) *end=(char *)p;
    if(overflow) { *__error()=ERANGE; return neg?LLONG_MIN:LLONG_MAX; }
    if(neg && value==limit) return LLONG_MIN;
    return neg?-(long long)value:(long long)value;
}
_Static_assert(LONG_MAX==LLONG_MAX,"LP64 guest");
API long strtol(const char *s,char **end,int base) { return (long)strtoll(s,end,base); }

API char *strerror(int code) {
    if((unsigned)code<sizeof(error_offsets)/sizeof(error_offsets[0]))
        return (char *)error_text+error_offsets[code];
    char *out=lab_error_buffer(),digits[10];
    size_t i=strlcpy(out,"Unknown error: ",48),n=0;
    unsigned value=(unsigned)code;
    if(code<0) { out[i++]='-'; value=0u-value; }
    do { digits[n++]='0'+value%10; value/=10; } while(value);
    while(n) out[i++]=digits[--n];
    out[i]=0;
    return out;
}
#undef API
