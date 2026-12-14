#include "../mach/guest.h"
#include "../xpc/provider.h"

__attribute__((noreturn)) void probe(void) {
    finish(serve_dictionary());
}
