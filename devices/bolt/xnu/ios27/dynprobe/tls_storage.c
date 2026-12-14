// Keep the Darwin TLV access in its own translation unit. The linker emits
// a descriptor and an initialized template for this private C11 variable.
#include "tls_state.h"
static _Thread_local PoolState state={.magic=POOL_MAGIC};
PoolState *current_pools(void) { return &state; }
