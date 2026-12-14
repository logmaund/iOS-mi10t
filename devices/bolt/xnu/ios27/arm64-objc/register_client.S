// int probe_register(unsigned index, void *object, void *decoy)
// Call each imported symbol through its own Mach-O stub. Only the named
// register holds the object. x0 holds a different live object on entry.
.text
.p2align 2
.globl _probe_register
_probe_register:
    stp x29, x30, [sp, #-160]!
    mov x29, sp
    stp x19, x20, [sp, #16]
    stp x21, x22, [sp, #32]
    stp x23, x24, [sp, #48]
    stp x25, x26, [sp, #64]
    str x1, [sp, #80]
    mov x8,  #8
    mov x19, #19
    mov x20, #20
    mov x21, #21
    mov x22, #22
    mov x23, #23
    mov x24, #24
    mov x25, #25
    mov x26, #26
.macro select_call number, label
    cmp w0, \number
    b.eq \label
.endm
#define RR(index,op,reg) select_call index, Lcall_##index
#include "registers.def"
#undef RR
    b Lfail

// Snapshot after placing the object. x8 is caller-saved.
.macro exercise label, reg, symbol, check
\label:
    mov \reg, x1
    mov x1, xzr
    mov x0, x2
    stp x19, x20, [sp, #96]
    stp x21, x22, [sp, #112]
    stp x23, x24, [sp, #128]
    stp x25, x26, [sp, #144]
    bl \symbol
    b \check
.endm
#define RR(index,op,reg) exercise Lcall_##index, reg, _objc_##op##_##reg, Lcheck_##op
#include "registers.def"
#undef RR
Lcheck_retain:
    ldr x9, [sp, #80]
    cmp x0, x9
    b.ne Lfail
Lcheck_release:
.macro compare_pair a, b, off
    ldp x9,x10,[sp, \off]
    cmp \a,x9
    b.ne Lfail
    cmp \b,x10
    b.ne Lfail
.endm
    compare_pair x19,x20,96
    compare_pair x21,x22,112
    compare_pair x23,x24,128
    compare_pair x25,x26,144
    mov w0, #1
    b Ldone
Lfail:
    mov w0, #0
Ldone:
    ldp x19, x20, [sp, #16]
    ldp x21, x22, [sp, #32]
    ldp x23, x24, [sp, #48]
    ldp x25, x26, [sp, #64]
    ldp x29, x30, [sp], #160
    ret
