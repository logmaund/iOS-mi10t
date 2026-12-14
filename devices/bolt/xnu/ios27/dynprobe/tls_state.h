// Fixed two-level stack for the ARC fixture. All mutable object and pool
// state belongs to a single XNU thread, including its weak destinations.
typedef struct {
    unsigned magic,role;
    long owner;
    void *objects[2],*pending[2];
    void **weak[2];
    unsigned refs[2],marks[2];
    unsigned depth,queued,pushes,pops,freed,destruction,invalid;
} PoolState;
enum { POOL_MAGIC=0x504f4f4c };
PoolState *current_pools(void);
