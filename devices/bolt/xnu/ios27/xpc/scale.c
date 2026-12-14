#include "../mach/guest.h"
#include "provider.h"

__attribute__((noreturn)) void probe(void) {
    finish(serve_dictionary());
}
