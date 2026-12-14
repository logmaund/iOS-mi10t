// Private project dictionary extension. No process-local addresses on the wire.
#pragma once
#include "../xpc/channel.h"
#include "data_map.h"
enum {
    data_offer=6300, data_released=6301, data_inline=48, data_page=16384,
    data_max=64*data_page
};
enum { share_ok=0, share_serial, share_size, share_shape, share_map, share_checksum };
static uint64_t share_update(uint64_t h,const uint8_t *p,size_t n) {
    for(size_t i=0;i<n;i++) h=(h^p[i])*1099511628211ull;
    return h;
}
static uint64_t share_hash(const uint8_t *p,size_t n) {
    return share_update(14695981039346656037ull,p,n);
}
