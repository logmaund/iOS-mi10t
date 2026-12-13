#include "enter_button.h"
#include <cassert>
#include <cstdio>
#include <vector>

int main() {
    EnterButton button;
    std::vector<bool> events;
    uint32_t now=0xffffff00u;
    bool fail=false;
    auto sample=[&](int duration,bool pressed,bool connected=true) {
        for(int i=0;i<duration;i+=5,now+=5) {
            button.poll(now,pressed,connected,[&](bool down){
                if(fail) return false;
                events.push_back(down);
                return true;
            });
        }
    };
    sample(50,true,false); sample(100,true); sample(50,false);
    sample(10,true); sample(5,false); sample(10,true); sample(5,false);
    assert(events.empty());
    sample(10000,true); // millis wraps while the key is down
    assert((events==std::vector<bool>{true,false}));
    sample(10,false); sample(40,true);
    assert(events.size()==2);
    sample(50,false); sample(35,true); sample(100,false);
    assert((events==std::vector<bool>{true,false,true,false}));
    sample(20,true); sample(100,true,false); sample(200,true);
    assert(events.size()==4);
    sample(50,false); sample(40,true); sample(500,false,false);
    assert(events.size()==5 && events.back());
    fail=true; sample(50,false); fail=false; sample(100,false);
    assert(events.size()==6 && !events.back());
    fail=true; sample(50,true); fail=false; sample(500,true);
    assert(events.size()==6);
    sample(100000,false); sample(50,true); sample(100,false);
    assert(events.size()==8 && events[6] && !events[7]);
    puts("Enter tests passed for taps, bounce, hold, startup, rollover, suspend, failure and long idle");
}
