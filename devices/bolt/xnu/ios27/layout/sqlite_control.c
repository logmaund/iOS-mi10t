// Standalone host control. This exercises only public SQLite operations.
// Run it outside the validator process so library state is independent.
#include <sqlite3.h>
#include <stdio.h>
_Static_assert(SQLITE_CONFIG_LOOKASIDE==13 && SQLITE_MISUSE==21 && SQLITE_ERROR==1,
               "SQLite result codes");
int main(void) {
    for(int i=0;i<4;i++) {
        if(sqlite3_shutdown()!=SQLITE_OK) return 1;
        if(sqlite3_config(SQLITE_CONFIG_LOOKASIDE,256+i*64,17+i)!=SQLITE_OK) return 2;
        if(sqlite3_config(31)!=SQLITE_ERROR) return 3;
        if(sqlite3_config(SQLITE_CONFIG_LOOKASIDE,0,0)!=SQLITE_OK) return 4;
        if(sqlite3_initialize()!=SQLITE_OK) return 5;
        if(sqlite3_config(SQLITE_CONFIG_LOOKASIDE,0,0)!=SQLITE_MISUSE) return 6;
    }
    if(sqlite3_shutdown()!=SQLITE_OK) return 7;
    puts("PASS host SQLite lookaside, unknown operation and late config");
    return 0;
}
