#include <mach/mach.h>
#ifndef MACH_MSGV_MAX_COUNT
typedef struct { mach_msg_size_t msgdh_size; uint32_t msgdh_reserved; } mach_msg_aux_header_t;
#endif
extern mach_port_t mach_reply_port(void);
