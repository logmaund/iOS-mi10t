#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <ptrauth.h>
#include "../../../dynprobe/class_lookup.h"

// Share the queue fixture's ownership header. Class and metaclass records
// themselves are immortal and carry a different, signed isa layout.
typedef struct { ClassRecord *isa; unsigned refs; } Counter;
typedef uintptr_t (*WordMethod)(void *,const char *,uintptr_t);
extern ClassRecord lab_root __asm__("_OBJC_CLASS_$_NSObject");
extern ClassRecord lab_meta __asm__("_OBJC_METACLASS_$_NSObject");
extern uintptr_t _objc_empty_cache[2];

void lab_classes_init(void);
bool lab_class_record(const void *);
void lab_dispose(Counter *);
#ifdef LAB_TEARDOWN
void lab_register_dealloc(ClassRecord *);
bool lab_class_has_dealloc(ClassRecord *);
bool lab_test_dealloc(void);
void lab_last_release(Counter *);
#endif
void run_objc_lab(void);
uintptr_t objc_client(void *,uintptr_t,Counter *);
uintptr_t objc_vectors(void *,void *);
const char *sel_registerName(const char *);
const char *sel_getUid(const char *);
const char *sel_getName(const char *);
ClassRecord *objc_getClass(const char *);
ClassRecord *objc_lookUpClass(const char *);
ClassRecord *object_getClass(const void *);
const char *object_getClassName(const void *);
const char *class_getName(ClassRecord *);
bool class_isMetaClass(ClassRecord *);
ClassRecord *class_getSuperclass(ClassRecord *);
size_t class_getInstanceSize(ClassRecord *);
void *object_getIndexedIvars(Counter *);
Counter *class_createInstance(ClassRecord *,size_t);
Counter *objc_alloc(ClassRecord *);
Counter *objc_alloc_init(ClassRecord *);
Counter *objc_opt_new(ClassRecord *);
ClassRecord *objc_opt_class(void *);
void *objc_opt_self(void *);
bool objc_opt_isKindOfClass(void *,ClassRecord *);
bool objc_opt_respondsToSelector(void *,const char *);
bool class_respondsToSelector(ClassRecord *,const char *);
const RelativeMethod *class_getInstanceMethod(ClassRecord *,const char *);
WordMethod class_getMethodImplementation(ClassRecord *,const char *);
WordMethod object_getMethodImplementation(void *,const char *);
uintptr_t objc_msgSend(void *,const char *,uintptr_t);
uintptr_t objc_msgSendSuper2(const Super *,const char *,uintptr_t);
Counter *objc_retain(Counter *);
void objc_release(Counter *);
Counter *objc_storeWeak(Counter **,Counter *);
Counter *objc_loadWeakRetained(Counter **);
void objc_destroyWeak(Counter **);
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *);
Counter *objc_autorelease(Counter *);
#ifdef LAB_CONSTRUCT
Counter *objc_autoreleaseReturnValue(Counter *);
unsigned lab_controller_preflight(void);
#endif

#ifdef LAB_LOOKUP
#include "cache_dispatch.h"
enum { LAB_MISSING, LAB_METADATA, LAB_BOUND, LAB_DELEGATE_REQUIRED };
#ifdef LAB_SCENE_ASSISTANT
int lab_check_delegate(Counter *);
void lab_drop_assistant(Counter *);
#endif
uint32_t lab_proxy_key(const void *);
ClassRecord *lab_proxy_class(const char *);
bool lab_proxy_bound(ClassRecord *,const char *);
int lab_proxy_send(void *,ClassRecord *,const char *,uintptr_t,uintptr_t *);
#endif

#ifdef LAB_INSTANCES
uint32_t lab_instance_bytes(uint32_t);
int lab_springboard_class(uint32_t);
bool lab_instance_eligible(ClassRecord *);
bool lab_instance_bound(ClassRecord *,const LabMethod *);
int lab_instance_send(void *,ClassRecord *,const LabMethod *,uintptr_t,uintptr_t *);
Counter *lab_instance_alloc(ClassRecord *,size_t);
void lab_instance_free(Counter *);
unsigned *lab_instance_refs(Counter *);
unsigned lab_retain_count(Counter *);
bool lab_initialized(Counter *);
bool lab_reject_init(Counter *);
unsigned lab_live_instances(void);
#ifdef LAB_AUTO_INIT
bool lab_prepare_class(ClassRecord *);
bool lab_test_auto_init(void);
#ifdef LAB_CONTROLLER_LIFETIME
bool lab_ui_initiate(Counter *);
bool lab_test_ui_lifetime(void);
#endif
#endif
unsigned lab_init_order(ClassRecord *);
int lab_instance_test(void);
void lab_instance_report(void);
#endif

#ifdef LAB_IVARS
#include "ivar_data.h"
const LabIvar *class_getInstanceVariable(ClassRecord *,const char *);
const char *ivar_getName(const LabIvar *);
const char *ivar_getTypeEncoding(const LabIvar *);
ptrdiff_t ivar_getOffset(const LabIvar *);
Counter *object_getIvar(Counter *,const LabIvar *);
void object_setIvar(Counter *,const LabIvar *,Counter *);
bool lab_store_object(Counter *,const LabIvar *,Counter *);
bool lab_scalar(Counter *,const LabIvar *,const char *,void *,size_t,bool);
void lab_drop_fields(Counter *);
bool lab_designated(uint32_t);
bool lab_field_bound(const LabMethod *);
#ifdef LAB_PROPERTIES
#include "property_data.h"
const LabProperty *class_getProperty(ClassRecord *,const char *);
const char *property_getName(const LabProperty *);
const char *property_getAttributes(const LabProperty *);
bool lab_property_bound(const LabMethod *);
int lab_property_send(Counter *,const LabMethod *,uintptr_t,uintptr_t *);
bool lab_property_double(Counter *,const char *,bool,double *);
#endif
int lab_field_send(Counter *,const LabMethod *,uintptr_t,uintptr_t *);
#endif
