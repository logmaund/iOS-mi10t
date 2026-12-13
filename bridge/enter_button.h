#pragma once
#include <stdint.h>

// One short Enter report per physical press, including when BOOT stays held.
class EnterButton {
    enum State { WaitForRelease, Released, Ready, Debounce, KeyDown };
    State state=WaitForRelease;
    uint32_t since=0;
public:
    template<class Send>
    void poll(uint32_t now, bool pressed, bool ready, Send send) {
        if(state==KeyDown) {
            if(ready && now-since>=70 && send(false)) state=WaitForRelease;
            return;
        }
        // Ignore a held button during startup, suspend or re-enumeration.
        if(!ready) {state=WaitForRelease; return;}
        switch(state) {
            case WaitForRelease:
                if(!pressed) {since=now; state=Released;}
                break;
            case Released:
                if(pressed) state=WaitForRelease;
                else if(now-since>=25) state=Ready;
                break;
            case Ready:
                if(pressed) {since=now; state=Debounce;}
                break;
            case Debounce:
                if(!pressed) state=Ready;
                else if(now-since>=25) {
                    state=send(true) ? KeyDown : WaitForRelease;
                    since=now;
                }
                break;
            case KeyDown: break;
        }
    }
};
