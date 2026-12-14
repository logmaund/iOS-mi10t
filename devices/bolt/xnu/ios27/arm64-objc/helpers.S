// ARM64 project runtime. Hand off the object to our normal ownership
// routines. Retain returns that same object in x0. No new stack frame.
.text
.p2align 2
.macro helper symbol, reg, target
    .globl \symbol
\symbol:
    mov x0, \reg
    b \target
.endm
#define RR(index,op,reg) helper _objc_##op##_##reg, reg, _objc_##op
#include "registers.def"
