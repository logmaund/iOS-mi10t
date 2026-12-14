// Share the project's register entry points. ARC also uses extra
// ownership variants for a block capture and a callee-saved local.
#include "../../../arm64-objc/helpers.S"
helper _objc_retain_x8, x8, _objc_retain
helper _objc_retain_x24, x24, _objc_retain
helper _objc_release_x26, x26, _objc_release
