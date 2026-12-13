// The only object a connected host can request is the completed run's log.
#pragma once
static int is_request(const uint8_t *bytes, size_t n, const char *key) {
    size_t i=0;
    for (; i<n && key[i]; ++i) if (bytes[i]!=(uint8_t)key[i]) return 0;
    return i==n && !key[i];
}

typedef int (*send_part)(const uint8_t *,size_t);
static int dispatch_log(const uint8_t *cmd,size_t n,const uint8_t *log,size_t size,send_part send) {
    if (is_request(cmd,n,"getvar:product"))
        return send((const uint8_t*)"OKAYboltlog",11)?0:-1;
    if (is_request(cmd,n,"getvar:version"))
        return send((const uint8_t*)"OKAY0.4",7)?0:-1;
    if (!is_request(cmd,n,"upload") || !log || !size || size>2097152)
        return send((const uint8_t*)"FAILlog only",12)?0:-1;
    uint8_t header[12]={'D','A','T','A'};
    for (unsigned i=0;i<8;i++)
        header[4+i]="0123456789abcdef"[(size>>(28-4*i))&15];
    if (!send(header,12)) return -1;
    for (size_t offset=0;offset<size;) {
        size_t part=size-offset;
        if (part>65536) part=65536;
        if (!send(log+offset,part)) return -1;
        offset+=part;
    }
    return send((const uint8_t*)"OKAY",4)?1:-1;
}
