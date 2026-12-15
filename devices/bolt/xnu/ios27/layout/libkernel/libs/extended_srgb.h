// Only the immutable extended-sRGB constant verified by the mapped-cache
// inventory is supported. Components are unassociated RGB and straight alpha.
// The linear counterpart has the same primaries and white point.
#include "system_lab.h"

typedef struct {
    unsigned references;
    const unsigned char *name;
    double slope,offset,encodedBreak,linearBreak;
} LabExtendedSRGB;

static unsigned colour_disposals;
#ifndef LAB_COLOUR_STORE
static LabExtendedSRGB *view_space;
#endif

LabExtendedSRGB *lab_create_extended_srgb(const void *name) {
    if(!name || name!=lab_colour_name) return NULL;
    LabExtendedSRGB *space=malloc_type_calloc(1,sizeof(*space),0x735247420001ULL);
    if(space) *space=(LabExtendedSRGB){1,lab_colour_name,12.92,0.055,0.04045,0.0031308};
    return space;
}
static LabExtendedSRGB *colour_retain(LabExtendedSRGB *space) {
    if(space && __atomic_fetch_add(&space->references,1,__ATOMIC_RELAXED)==UINT32_MAX)
        __builtin_trap();
    return space;
}
static void colour_release(LabExtendedSRGB *space) {
    if(space && __atomic_sub_fetch(&space->references,1,__ATOMIC_ACQ_REL)==0) {
        colour_disposals++;
        free(space);
    }
}

// No libm dependency in the guest. For 2.4 and its reciprocal, scale the
// radicand by 2^denominator, then find the root in [1,2] by bisection.
// The input is finite, strictly positive and above the linear segment.
static double colour_power(double value,unsigned numerator,unsigned denominator) {
    double unit=(double)(1U<<denominator),scale=1;
    while(value>=unit) { value/=unit; scale*=2; }
    while(value<1) { value*=unit; scale*=0.5; }
    double lo=1,hi=2;
    for(unsigned i=0;i<54;i++) {
        double mid=(lo+hi)*0.5,p=1;
        for(unsigned j=0;j<denominator;j++) p*=mid;
        if(p<value) lo=mid;
        else hi=mid;
    }
    double root=hi*scale,result=1;
    for(unsigned i=0;i<numerator;i++) result*=root;
    return result;
}

// On malformed or unrepresentable inputs leave the destination untouched.
// Conversion may be in place. Never clamp out-of-gamut RGB to the unit cube.
bool lab_extended_transform(const LabExtendedSRGB *space,const double *rgba,
                            double *output,bool toLinear) {
    if(!space || !rgba || !output || !__builtin_isfinite(rgba[3])) return false;
    double result[4]={0,0,0,rgba[3]};
    for(unsigned i=0;i<3;i++) {
        double x=__builtin_fabs(rgba[i]),y;
        if(!__builtin_isfinite(x)) return false;
        double a=space->offset;
        if(toLinear)
            y=x<=space->encodedBreak?x/space->slope:colour_power((x+a)/(1+a),12,5);
        else
            y=x<=space->linearBreak?x*space->slope:(1+a)*colour_power(x,5,12)-a;
        if(!__builtin_isfinite(y)) return false;
        result[i]=__builtin_copysign(y,rgba[i]);
    }
    memcpy(output,result,sizeof(result));
    return true;
}

static int colour_vectors(LabExtendedSRGB *space) {
    // Core Graphics reference samples in both directions, then round trips.
    static const double cases[][3][4]={
        {{-0.5,0.5,1.25,0.625},{-0.214041144,0.214041144,1.665940046,0.625},
         {-0.735356987,0.735356987,1.102795005,0.625}},
        {{-1.5,0,2,1},{-2.537154913,0,4.953845501,1},
         {-1.194176674,0,1.353256106,1}},
        {{-0.02,0.001,0.18,0.4},{-0.001547988,0.000077399,0.027211778,0.4},
         {-0.151703745,0.012920001,0.461356163,0.4}}
    };
    for(unsigned i=0;i<sizeof(cases)/sizeof(cases[0]);i++) {
        for(unsigned d=0;d<2;d++) {
            double v[4];
            REQUIRE(lab_extended_transform(space,cases[i][0],v,d==0));
            for(unsigned j=0;j<3;j++) REQUIRE(__builtin_fabs(v[j]-cases[i][1+d][j])<0.000001);
            REQUIRE(v[3]==cases[i][0][3]);
            REQUIRE(lab_extended_transform(space,v,v,d!=0));
            for(unsigned j=0;j<4;j++) REQUIRE(__builtin_fabs(v[j]-cases[i][0][j])<1e-12);
        }
    }
    double low[4]={-0.04045,0.04045,-0.0,1},v[4];
    REQUIRE(lab_extended_transform(space,low,v,true));
    REQUIRE(v[0]==-0.04045/12.92 && v[1]==0.04045/12.92 && __builtin_signbit(v[2]));
    low[0]=-0.0031308; low[1]=0.0031308;
    REQUIRE(lab_extended_transform(space,low,v,false));
    REQUIRE(v[0]==-0.0031308*12.92 && v[1]==0.0031308*12.92);
    double bad_input[4]={0.5,1.2,__builtin_nan(""),1},dest[4]={1,2,3,4};
    REQUIRE(!lab_extended_transform(space,bad_input,dest,true));
    bad_input[2]=__builtin_inf();
    REQUIRE(!lab_extended_transform(space,bad_input,dest,false));
    bad_input[2]=__DBL_MAX__;
    REQUIRE(!lab_extended_transform(space,bad_input,dest,true));
    REQUIRE(!lab_extended_transform(NULL,low,dest,true) && !lab_extended_transform(space,NULL,dest,true));
    REQUIRE(!lab_extended_transform(space,low,NULL,true));
    REQUIRE(dest[0]==1 && dest[1]==2 && dest[2]==3 && dest[3]==4);
    return 1;
}

#ifdef LAB_COLOUR_STORE
#include "colour_store.h"
#else
// Continue from the real operand returned by the unchanged +initialize
// prefix. This is guest code, including the isolated owning global. Do not
// mark UIKit initialized or advance past its subsequent tail call.
static int colour_handoff(const void *operand) {
    REQUIRE(!view_space && !colour_disposals && !lab_create_extended_srgb(NULL) &&
            !lab_create_extended_srgb(lab_hash_receiver));
    view_space=lab_create_extended_srgb(operand);
    REQUIRE(view_space && view_space->name==operand && view_space->references==1);
    LabExtendedSRGB *reader=colour_retain(view_space);
    REQUIRE(reader==view_space && reader->references==2 && colour_vectors(reader));
    colour_release(reader);
    REQUIRE(!colour_disposals && view_space->references==1);
    return 1;
}
static int colour_finish(void) {
    LabExtendedSRGB *old=view_space;
    view_space=NULL;
    REQUIRE(old && old->references==1 && !colour_disposals);
    colour_release(old);
    return colour_disposals==1;
}
#endif
