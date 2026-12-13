#pragma once
#include <stdint.h>
#include <string.h>

// Only the user-selected UEFI menu has a keyboard interface.
namespace menu {
enum Mode : uint8_t { Disk, Idle, Armed, Busy };
inline uint8_t usage(uint8_t a) {
    switch (a) {
        case 1: return 0x52; // Up
        case 2: return 0x51; // Down
        case 3: return 0x28; // Enter
        default: return 0;
    }
}
inline bool stop(uint32_t elapsed, uint32_t flags, bool lost, bool cancel) {
    return elapsed >= 90000 || (flags & 0x3f80ffffu) || lost || cancel;
}
enum Reason : uint8_t { Ready, Waiting, Suspended, Endpoint, Settling, Expired, StartedEFI, Removed, Cancelled };
struct Gate {
    uint32_t since=0;
    bool stable=false;
    Reason closed=Ready;
    Reason step(uint32_t elapsed,uint32_t flags,bool lost,bool cancel,bool mounted,bool suspended,bool hid) {
        if (closed!=Ready) return closed;
        if (stop(elapsed,flags,lost,cancel)) {
            closed=cancel ? Cancelled : lost ? Removed : elapsed>=90000 ? Expired : StartedEFI;
            return closed;
        }
        if (!mounted || suspended || !hid) {
            stable=false;
            return !mounted ? Waiting : suspended ? Suspended : Endpoint;
        }
        if (!stable) {since=elapsed;stable=true;}
        return elapsed-since>=300 ? Ready : Settling;
    }
};
struct Challenge {
    uint8_t data[21]{};
    uint32_t issued=0;
    bool valid=false;
    void issue(uint32_t now, const uint8_t *status) {
        memcpy(data,status,20);
        issued=now;
        valid=data[8]==Armed;
    }
    template<class Sign>
    uint8_t consume(uint32_t now, const uint8_t *msg, size_t size, Sign sign) {
        bool ready=valid;
        valid=false;
        if (!ready || now-issued>=3000 || size!=17 || !usage(msg[0])) return 0;
        data[20]=msg[0];
        uint8_t digest[32];
        if(!sign(data,sizeof(data),digest)) return 0;
        volatile uint8_t diff=0;
        for (unsigned i=0;i<16;i++) diff |= digest[i]^msg[i+1];
        return diff ? 0 : msg[0];
    }
};
}
