.text
.p2align 2
.global cleomod_call_integer_context_a64
.type cleomod_call_integer_context_a64, %function

// uintptr_t cleomod_call_integer_context_a64(
//     const uintptr_t* arguments, uintptr_t function_address)
//
// AAPCS64 integer-only bridge:
//   x0-x7  <- arguments[0..7]
//   stack  <- arguments[8..49] (42 x 8-byte slots)
//   x0     <- function return value
//
// SP remains 16-byte aligned at the call boundary. Only caller-saved scratch
// registers are used; x29/x30 are preserved across BLR.
cleomod_call_integer_context_a64:
    stp     x29, x30, [sp, #-16]!
    mov     x29, sp

    // 42 overflow arguments * 8 bytes = 336 bytes (16-byte aligned).
    sub     sp, sp, #336
    mov     x9, x0
    mov     x10, x1
    add     x13, x9, #64
    mov     x14, sp
    mov     x11, #0

.Lcopy_stack_arguments:
    cmp     x11, #42
    b.hs    .Lcall_target

    ldr     x12, [x13, x11, lsl #3]
    str     x12, [x14, x11, lsl #3]
    add     x11, x11, #1
    b       .Lcopy_stack_arguments

.Lcall_target:
    ldp     x0, x1, [x9, #0]
    ldp     x2, x3, [x9, #16]
    ldp     x4, x5, [x9, #32]
    ldp     x6, x7, [x9, #48]
    blr     x10

    add     sp, sp, #336
    ldp     x29, x30, [sp], #16
    ret

.size cleomod_call_integer_context_a64, .-cleomod_call_integer_context_a64
