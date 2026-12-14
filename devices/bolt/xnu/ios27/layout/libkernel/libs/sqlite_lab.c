// Private state for the relocated SQLite and AppSupport routines. The guest
// never calls into the mapped cache or opens a database.
#include "init.h"
#define VERIFY(e) do { if(!(e)) { say("LIBKERNEL SQLite failure "); say_number(__LINE__); say("\n"); return 0; } } while(0)
extern int sqlite3_config(int,...);
extern void CPSqliteSetDefaultPageCacheSize(int);
extern void CPSqliteSetDefaultSharedCacheModeEnabledState(int);
enum { LOOKASIDE=13, MISUSE=21 };
int lab_sql_initialized,lab_sql_lookaside[2]={1200,40};
int lab_sql_pages=-1,lab_sql_sharing;
const char lab_sql_kind[]="misuse";
const char lab_sql_format[]="%s at line %d of [%.10s]";
const char lab_sql_source[]="8fa8248e303219400c646a885e36dfc52eae33d83f4412e3f369b2be5373aapl";
static unsigned runs,pairs,late,invalid,limits,logs,bad;

void lab_sql_log(int code,const char *format,...) {
    __builtin_va_list args;
    __builtin_va_start(args,format);
    const char *kind=__builtin_va_arg(args,const char *);
    int line=__builtin_va_arg(args,int);
    const char *source=__builtin_va_arg(args,const char *);
    __builtin_va_end(args);
    if(!lab_sql_initialized || code!=MISUSE || format!=lab_sql_format ||
       kind!=lab_sql_kind || line!=0x30295 || source!=lab_sql_source) bad++;
    logs++;
}

static int state(int size,int slots,int pages,int sharing) {
    return lab_sql_lookaside[0]==size && lab_sql_lookaside[1]==slots &&
           lab_sql_pages==pages && lab_sql_sharing==sharing;
}

int lab_sql_begin(unsigned pass) {
    VERIFY(pass==runs && !lab_sql_initialized && logs==pass && !bad);
    VERIFY(pass ? state(0,0,10,1) : state(1200,40,-1,0));
    // Nonzero, unequal arguments test both variadic slots on the Darwin ABI.
    int size=256+(int)pass*64,slots=17+(int)pass,pages=32+(int)pass;
    VERIFY(!sqlite3_config(LOOKASIDE,size,slots));
    VERIFY(state(size,slots,pass?10:-1,pass?1:0));
    pairs++;
    CPSqliteSetDefaultPageCacheSize(pages);
    CPSqliteSetDefaultSharedCacheModeEnabledState(0);
    VERIFY(state(size,slots,pages,0));
    CPSqliteSetDefaultPageCacheSize(pass&1?-1:9);
    VERIFY(state(size,slots,pages,0));
    limits++;
    VERIFY(sqlite3_config(31)==1 && state(size,slots,pages,0) && logs==pass);
    invalid++;
    // Model a late configuration request without initializing a database.
    lab_sql_initialized=1;
    int rc=sqlite3_config(LOOKASIDE,0,0);
    lab_sql_initialized=0;
    VERIFY(rc==MISUSE && logs==pass+1 && !bad && state(size,slots,pages,0));
    late++;
    return 1;
}

int lab_sql_result(unsigned pass) {
    VERIFY(pass==runs && !bad && !lab_sql_initialized && logs==pass+1);
    VERIFY(state(0,0,10,1));
    runs++;
    return 1;
}
void lab_sql_summary(void) {
    say("LIBKERNEL SB SQLite "); say_number(runs); say(" configurations, lookaside ");
    say_number(lab_sql_lookaside[0]); say(" x "); say_number(lab_sql_lookaside[1]);
    say(", page cache "); say_number(lab_sql_pages); say(", shared cache "); say_number(lab_sql_sharing);
    say("\nLIBKERNEL SB SQLite "); say_number(pairs); say(" distinct argument pairs, ");
    say_number(late); say(" late refusals, "); say_number(invalid); say(" invalid operations, ");
    say_number(limits); say(" page limits\n");
}
