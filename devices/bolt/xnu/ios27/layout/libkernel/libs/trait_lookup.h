// Compare implementation identities from the mapped cache without invoking
// either getter. The subclass executes the same initializer entry as the base.
const char lab_trait_selector[]="traitCollection";
static const char method_query[]="instanceMethodForSelector:";
static struct {
    ClassRecord *receiver[2];
    uintptr_t address[2];
    const void *image[2];
    unsigned queries,images;
} trait;

uintptr_t lab_trait_method(ClassRecord *cls,void *cmd,const char *selector) {
    unsigned i=trait.queries;
    if(i>=2 || trait.images!=i || selector!=lab_trait_selector) __builtin_trap();
    trait.receiver[i]=cls;
    uintptr_t address=objc_msgSend(cls,method_query,(uintptr_t)selector);
    if(!address) __builtin_trap();
    trait.address[i]=address;
    trait.queries++;
    return address;
}
const void *lab_trait_image(uintptr_t address) {
    unsigned i=trait.images;
    if(i>=2 || trait.queries!=i+1 || address!=trait.address[i]) __builtin_trap();
    const void *header=lab_cache_header(address);
    if(!header) __builtin_trap();
    trait.image[i]=header;
    trait.images++;
    return header;
}
static int trait_subclass(ClassRecord *base) {
    ClassRecord *child=lab_proxy_class("SBHomeScreenViewController");
    REQUIRE(base && child && class_getSuperclass(child)==base && lab_class_has_dealloc(child));
    LabMethod hit;
    REQUIRE(lab_table_find(lab_proxy_key(child),lab_trait_selector,&hit) &&
            hit.key==lab_proxy_key(base) && !strcmp(hit.owner,"UIViewController") &&
            !strcmp(hit.types,"@16@0:8") &&
            !strcmp(hit.source,"/System/Library/PrivateFrameworks/UIKitCore.framework/UIKitCore"));
    REQUIRE(lab_table_find(lab_proxy_key(object_getClass(child)),"initialize",&hit) &&
            hit.key==lab_proxy_key(object_getClass(base)));
    uintptr_t missing=1;
    REQUIRE(lab_proxy_send(child,object_getClass(child),method_query,
            (uintptr_t)"labMissingTraitSelector",&missing)==LAB_MISSING && !missing && !lab_cache_header(missing));
    REQUIRE(objc_msgSend(base,method_query,(uintptr_t)lab_trait_selector)==0x184877e48ULL &&
            objc_msgSend(child,method_query,(uintptr_t)lab_trait_selector)==0x184877e48ULL);
    uintptr_t parent_load=objc_msgSend(base,method_query,(uintptr_t)"loadView");
    uintptr_t child_load=objc_msgSend(child,method_query,(uintptr_t)"loadView");
    REQUIRE(parent_load==0x1848aba94ULL && child_load==0x225288150ULL);
    const void *ui=lab_cache_header(parent_load),*sb=lab_cache_header(child_load);
    REQUIRE(ui && sb && ui!=sb);
    say("ROOTINIT lookup inherited traitCollection, distinct loadView, missing rejected\n");
    REQUIRE(!trait.queries && !trait.images);
    lab_ca_start_controller(child);
    REQUIRE(trait.queries==2 && trait.images==2 && trait.receiver[0]==base && trait.receiver[1]==child);
    REQUIRE(trait.address[0]==0x184877e48ULL && trait.address[1]==trait.address[0] &&
            trait.image[0]==ui && trait.image[1]==ui);
    say("ROOTINIT SBHomeScreenViewController inherited +initialize returned, 2 UIKitCore lookups\n");
    return 1;
}
