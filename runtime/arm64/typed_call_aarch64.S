.text
.p2align 2
.global cleomod_aapcs64_call_raw
.type cleomod_aapcs64_call_raw, %function

// AAPCS64 scalar call bridge:
// x0-x7 receive the independent GPR argument bank.
// v0-v7 receive the independent F32 argument bank.
// Overflow arguments are copied to 8-byte stack slots in source order.
// The outgoing SP is 16-byte aligned at the BLR call boundary.
cleomod_aapcs64_call_raw:
    stp     x29, x30, [sp, #-16]!
    mov     x29, sp
    stp     x19, x20, [sp, #-16]!
    stp     x21, x22, [sp, #-16]!
    stp     x23, x24, [sp, #-16]!
    stp     x25, x26, [sp, #-16]!

    mov     x19, x0
    mov     x20, x1
    mov     x21, x2
    mov     x22, x3
    mov     x23, x4
    mov     x24, x5
    mov     x25, x6

    // Round stack slot count up to an even number of 8-byte slots.
    add     x26, x22, #1
    bic     x26, x26, #1
    lsl     x26, x26, #3
    sub     sp, sp, x26

    mov     x9, #0
.Lcopy_typed_stack:
    cmp     x9, x22
    b.hs    .Lload_typed_registers
    ldr     x10, [x21, x9, lsl #3]
    str     x10, [sp, x9, lsl #3]
    add     x9, x9, #1
    b       .Lcopy_typed_stack

.Lload_typed_registers:
    ldp     x0, x1, [x19, #0]
    ldp     x2, x3, [x19, #16]
    ldp     x4, x5, [x19, #32]
    ldp     x6, x7, [x19, #48]

    ldr     s0, [x20, #0]
    ldr     s1, [x20, #4]
    ldr     s2, [x20, #8]
    ldr     s3, [x20, #12]
    ldr     s4, [x20, #16]
    ldr     s5, [x20, #20]
    ldr     s6, [x20, #24]
    ldr     s7, [x20, #28]

    blr     x23

    str     x0, [x24]
    str     s0, [x25]
    mov     w0, #0

    add     sp, sp, x26
    ldp     x25, x26, [sp], #16
    ldp     x23, x24, [sp], #16
    ldp     x21, x22, [sp], #16
    ldp     x19, x20, [sp], #16
    ldp     x29, x30, [sp], #16
    ret

.size cleomod_aapcs64_call_raw, .-cleomod_aapcs64_call_raw
