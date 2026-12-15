// Share the project's register entry points. ARC also uses extra
// ownership variants for a block capture and a callee-saved local.
#include "../../../arm64-objc/helpers.S"
helper _objc_retain_x8, x8, _objc_retain
helper _objc_retain_x24, x24, _objc_retain
helper _objc_release_x26, x26, _objc_release
#ifdef LAB_TEARDOWN
helper _objc_retain_x22, x22, _objc_retain
#endif
#ifdef LAB_OBJC_RUNTIME
// Pool draining passes the next object in x9.
helper _objc_release_x9, x9, _objc_release
#endif
