#include "init.h"
#undef O_WRONLY
#include <sys/stat.h>
#include <sys/fcntl.h>
#include <unistd.h>
#include <errno.h>
#include "byte_strings.h"
#include "system_lab.h"
#include "../../../dynprobe/xnu_wait.h"

static __attribute__((noreturn)) void failure(int line) {
    say("LIBKERNEL system failure "); say_number(line); say("\n");
    syscall6(SYS_exit,246,0,0,0,0,0);
    __builtin_unreachable();
}
#define REQUIRE(x) do { if(!(x)) failure(__LINE__); } while(0)

static LabRecursive gate;
static unsigned attempted[2],count,mask;

void system_begin(void) {
    os_unfair_lock_assert_not_owner(&gate.lock);
    os_unfair_recursive_lock_lock_with_options(&gate,0);
    os_unfair_recursive_lock_lock_with_options(&gate,0);
    os_unfair_lock_assert_owner(&gate.lock);
    REQUIRE(gate.depth==2 && !os_unfair_lock_trylock(&gate.lock));
}

void system_worker(unsigned i) {
    os_unfair_lock_assert_not_owner(&gate.lock);
    REQUIRE(!os_unfair_lock_trylock(&gate.lock));
    publish(attempted+i,1);
    for(unsigned j=0;j<64;j++) {
        if(i) os_unfair_lock_lock(&gate.lock);
        else os_unfair_lock_lock_with_options(&gate.lock,0);
        os_unfair_lock_assert_owner(&gate.lock);
        REQUIRE(!gate.depth);
        mask|=1u<<i;
        count++;
        os_unfair_lock_unlock(&gate.lock);
    }
}

void system_release(void) {
    REQUIRE(await_phase(attempted,1) && await_phase(attempted+1,1));
    // At least one worker must have marked the word contended.
    for(unsigned n=0;__atomic_load_n(&gate.lock.owner,__ATOMIC_RELAXED)&1;n++) {
        REQUIRE(n<1000);
        syscall6(wait_call,compare_wait,(long)attempted,1,1000,0,0);
    }
    os_unfair_recursive_lock_unlock(&gate);
    os_unfair_lock_assert_owner(&gate.lock);
    REQUIRE(gate.depth==1 && !count && !mask);
    os_unfair_recursive_lock_unlock(&gate);
}

static void allocations(void) {
    uint64_t type=0x7465737400000001ull;
    REQUIRE(!malloc_size(NULL));
    unsigned char *p=malloc(24);
    REQUIRE(p && malloc_size(p)>=24);
    p[23]=99;
    p=realloc(p,48);
    REQUIRE(p && malloc_size(p)>=48 && p[23]==99);
    free(p);
    p=malloc_type_malloc(37,type);
    REQUIRE(p && malloc_size(p)>=37);
    for(unsigned i=0;i<37;i++) p[i]=i+1;
    p=malloc_type_realloc(p,16397,type);
    REQUIRE(p && malloc_size(p)==16397);
    p[16396]=39;
    REQUIRE(!malloc_type_realloc(p,65537,type) && *__error()==ENOMEM);
    REQUIRE(malloc_size(p)==16397 && p[16396]==39);
    for(unsigned i=0;i<37;i++) REQUIRE(p[i]==i+1);
    free(p);
    p=malloc_type_calloc(7,11,type);
    REQUIRE(p && malloc_size(p)>=77);
    for(unsigned i=0;i<77;i++) REQUIRE(!p[i]);
    free(p);
    *__error()=0;
    REQUIRE(!malloc_type_calloc(SIZE_MAX/2+1,2,type) && *__error()==ENOMEM);
}

static void files(void) {
    const char *path="/sbin/launchd";
    struct stat a,b,c;
    REQUIRE(!access(path,R_OK) && !stat(path,&a) && S_ISREG(a.st_mode) && a.st_size>=32);
    int dir=open("/sbin",O_RDONLY|O_DIRECTORY);
    REQUIRE(dir>=0 && !fstatat(dir,"launchd",&b,0));
    int fd=openat(dir,"launchd",O_RDONLY);
    REQUIRE(fd>=0 && !fstat(fd,&c));
    REQUIRE(a.st_dev==b.st_dev && a.st_dev==c.st_dev && a.st_ino==b.st_ino &&
            a.st_ino==c.st_ino && a.st_size==b.st_size && a.st_size==c.st_size);
    int dupfd=fcntl(fd,F_DUPFD,8);
    REQUIRE(dupfd>=8 && !fcntl(fd,F_SETFD,FD_CLOEXEC));
    REQUIRE(fcntl(fd,F_GETFD)==FD_CLOEXEC && !fcntl(dupfd,F_GETFD));
    uint32_t word;
    REQUIRE(read(fd,&word,4)==4 && word==0xfeedfacf && !close(fd));
    REQUIRE(read(dupfd,&word,4)==4 && word==0x0100000c && !close(dupfd));
    REQUIRE(fstat(fd,&c)==-1 && *__error()==EBADF);
    REQUIRE(read(fd,&word,4)==-1 && *__error()==EBADF);
    REQUIRE(close(dupfd)==-1 && *__error()==EBADF);
    REQUIRE(fstatat(dir,"absent-file",&b,0)==-1 && *__error()==ENOENT);
    REQUIRE(openat(dir,"absent-file",O_RDONLY)==-1 && *__error()==ENOENT);
    REQUIRE(fcntl(dir,-1)==-1 && *__error()==EINVAL);
    REQUIRE(!close(dir));
    REQUIRE(stat("/sbin/absent-file",&a)==-1 && *__error()==ENOENT);
    REQUIRE(access("/sbin/absent-file",R_OK)==-1 && *__error()==ENOENT);
    REQUIRE(open("/sbin/absent-file",O_RDONLY)==-1 && *__error()==ENOENT);
}

void run_system_lab(void) {
    REQUIRE(count==128 && mask==3 && !gate.depth && os_unfair_lock_trylock(&gate.lock));
    os_unfair_lock_unlock(&gate.lock);
    os_unfair_lock_assert_not_owner(&gate.lock);
    int saved=*__error();
    allocations();
    files();
    *__error()=saved;
}
