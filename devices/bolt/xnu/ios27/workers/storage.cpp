#include "jobs.h"
struct History {
    Record record;
    ~History() { record_destroyed(&record); }
};
extern "C" Record *current_record(void) {
    static thread_local History history={{0,0x574f524b,0,0,0}};
    return &history.record;
}
