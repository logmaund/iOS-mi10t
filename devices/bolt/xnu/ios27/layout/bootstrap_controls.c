// Host-only checks of the pure validators and single-owner transaction
// counters. No guest Mach calls or system bootstrap operations run here.
#define bootstrap_check_in lab_check_in
#define bootstrap_register2 lab_register2
#define bootstrap_look_up2 lab_look_up2
#define bootstrap_strerror lab_strerror
#define os_transaction_create lab_transaction_create
#include "bootstrap_api.h"
#define REQUIRE(test) do { if(!(test)) return __LINE__; } while(0)
int main(void) {
    Body b={0};
    REQUIRE(!bs_name(&b,NULL) && !bs_name(&b,""));
    REQUIRE(bs_name(&b,"12345678901234567890123") && !b.name[23]);
    REQUIRE(!bs_name(&b,"123456789012345678901234"));
    Right good=transfer(42,bs_move_receive);
    REQUIRE(bs_receive_descriptor(good) && !valid_right(good));
    Right bad=good;
    bad.disposition=SEND_RIGHT;
    REQUIRE(!bs_receive_descriptor(bad) && valid_right(bad));
    bad=good; bad.name=0;
    REQUIRE(!bs_receive_descriptor(bad));
    bad.name=UINT32_MAX;
    REQUIRE(!bs_receive_descriptor(bad));
    bad=good; bad.count=2;
    REQUIRE(!bs_receive_descriptor(bad));
    bad=good; bad.type=1;
    REQUIRE(!bs_receive_descriptor(bad));
    bad=good; bad.pad=1;
    REQUIRE(!bs_receive_descriptor(bad));
    bad=good; bad.zero=1;
    REQUIRE(!bs_receive_descriptor(bad));

    REQUIRE(!os_transaction_create(NULL) && !os_transaction_create("") &&
            !os_transaction_create("12345678901234567890123456789012"));
    os_transaction_t tokens[4];
    for(unsigned i=0;i<4;i++) {
        tokens[i]=os_transaction_create("job");
        REQUIRE(tokens[i] && bs_lifetime.live==i+1);
    }
    REQUIRE(!os_transaction_create("overflow") && !bs_should_exit());
    REQUIRE(bs_release(tokens[3]) && !bs_release(tokens[3]) && !bs_retain(tokens[3]));
    tokens[3]=os_transaction_create("replacement");
    REQUIRE(tokens[3] && bs_lifetime.live==4 && bs_retain(tokens[0]));
    bs_lifetime.draining=1;
    for(unsigned i=0;i<4;i++)
        REQUIRE(bs_release(tokens[i]) && !bs_should_exit() && !os_transaction_create("late"));
    REQUIRE(bs_lifetime.live==1 && bs_release(tokens[0]) && bs_should_exit());
    return 0;
}
