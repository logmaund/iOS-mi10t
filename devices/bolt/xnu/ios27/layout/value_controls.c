// Host-only parser checks. A service can also reject a syntactically valid
// request for lacking a job, so exercise the wire grammar independently.
#include "value_wire.h"
#define REQUIRE(test) do { if(!(test)) return __LINE__; } while(0)
#define INVALID(...) do { \
    const uint8_t bytes[]={__VA_ARGS__}; \
    REQUIRE(!xv_validate(&tree,(Slice){bytes,sizeof(bytes)})); \
} while(0)
int main(void) {
    XVTree tree;
    const uint8_t good[]={
        XV_DICT,2,1,'a',XV_ARRAY,3,XV_STRING,4,0xf0,0x9f,0x8e,0xb5,
        XV_DATA,2,0,255,XV_BOOL,1,1,'b',XV_DICT,1,1,'a',XV_STRING,0
    };
    REQUIRE(xv_validate(&tree,(Slice){good,sizeof(good)}));
    REQUIRE(tree.used==7 && tree.items[1].next==5 && tree.items[5].next==7);
    for(unsigned n=0;n<sizeof(good);n++) REQUIRE(!xv_validate(&tree,(Slice){good,n}));
#ifdef LAB_ENDPOINTS
    const uint8_t timed[]={XV_DICT,2,1,'t',XV_DATE,0,0,0,0,0,0,0,128,
        1,'u',XV_UUID,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,255};
    REQUIRE(xv_validate(&tree,(Slice){timed,sizeof(timed)}));
    REQUIRE(tree.items[1].count==8 && tree.items[2].count==16);
    for(unsigned n=0;n<sizeof(timed);n++) REQUIRE(!xv_validate(&tree,(Slice){timed,n}));
    INVALID(XV_DICT,1,1,'t',XV_DATE,0,1,2,3,4,5,6);
    INVALID(XV_DICT,1,1,'x',XV_ENDPOINT,1,2,3,4);
#endif
#ifdef LAB_OBJECTS
    const uint8_t with_null[]={XV_DICT,1,1,'x',XV_ARRAY,2,XV_NULL,XV_NULL};
    REQUIRE(xv_validate(&tree,(Slice){with_null,sizeof(with_null)}));
    REQUIRE(tree.used==4 && tree.items[2].count==0 && tree.items[3].kind==XV_NULL);
    INVALID(XV_DICT,1,1,'v',XV_NULL,0);
    INVALID(XV_DICT,1,1,'v',XV_ARRAY,2,XV_NULL);
#ifdef LAB_TRANSFER
    INVALID(XV_DICT,1,1,'v',XV_FD);
    INVALID(XV_DICT,1,1,'v',XV_FD,3,0,0,0);
    INVALID(XV_DICT,1,1,'v',XV_ERROR);
#endif
#endif
    INVALID(XV_DICT,0,0);
    INVALID(XV_ARRAY,0);
    INVALID(XV_DICT,1,0,XV_BOOL,1);
    INVALID(XV_DICT,2,1,'a',XV_BOOL,0,1,'a',XV_BOOL,1);
    INVALID(XV_DICT,1,1,'x',XV_BOOL,2);
    INVALID(XV_DICT,1,1,'x',XV_CONN);
    INVALID(XV_DICT,1,1,'x',XV_INT,1);
    INVALID(XV_DICT,1,1,'x',XV_STRING,2,0xc0,0xaf);
    INVALID(XV_DICT,1,1,'x',XV_STRING,3,0xed,0xa0,0x80);
    INVALID(XV_DICT,1,1,'x',XV_STRING,4,0xf4,0x90,0x80,0x80);
    INVALID(XV_DICT,1,1,'x',XV_STRING,1,0);
    INVALID(XV_DICT,1,1,'x',XV_ARRAY,9);
    INVALID(XV_DICT,1,1,'x',XV_ARRAY,1,XV_ARRAY,1,XV_ARRAY,1,
            XV_ARRAY,1,XV_ARRAY,1,XV_BOOL,1);
    uint8_t edge[xv_bytes+1]={XV_DICT,1,1,'x',XV_DATA,xv_bytes-6};
    REQUIRE(xv_validate(&tree,(Slice){edge,xv_bytes}));
    edge[5]++;
    REQUIRE(!xv_validate(&tree,(Slice){edge,sizeof(edge)}));
    return 0;
}
