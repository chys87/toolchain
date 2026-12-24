/*
 * cbu - chys's basic utilities
 * Copyright (c) 2019, 2020, chys <admin@CHYS.INFO>
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *     * Redistributions of source code must retain the above copyright
 *       notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above copyright
 *       notice, this list of conditions and the following disclaimer in the
 *       documentation and/or other materials provided with the distribution.
 *     * Neither the name of chys <admin@CHYS.INFO> nor the
 *       names of its contributors may be used to endorse or promote products
 *       derived from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY chys <admin@CHYS.INFO> ''AS IS'' AND ANY
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
 * WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL chys <admin@CHYS.INFO> BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
 * SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#if defined __x86_64__

#include <asm/unistd_64.h>
#define FUTEX_WAKE_PRIVATE 0x81
#define FUTEX_WAIT_PRIVATE 0x80

#if defined __CET__ && (__CET__ & 1)
#  define CBU_MUTEX_X86_ENDBR endbr64
#else
#  define CBU_MUTEX_X86_ENDBR
#endif

    .section .text.mutex_asm,"ax",@progbits
    .align 16
    .globl cbu_mutex_unlock_wake_asm

    // This "function" preserves red zone. Returns to R8
    //; Input: RDI (ptr); R8 (ret)
    //; Output: RAX/RCX/RDX/RSI/R11 = garbage. RDI/R8 preserved
cbu_mutex_unlock_wake_asm:
    CBU_MUTEX_X86_ENDBR
    xorl    %ecx, %ecx
    movl    $FUTEX_WAKE_PRIVATE, %esi
    movl    $1, %edx
    movl    %ecx, (%rdi)
    movl    $__NR_futex, %eax
    syscall                # Destroys rax, r11, rcx
    jmp     *%r8
    ud2


    .align 16,,10
    .align 8
    .globl cbu_mutex_lock_wait_asm

    // This "function" preserves red zone. Returns to R8
    //; Input: EAX (c); RDI (ptr); R8 (ret)
    //; Output: RAX/RCX/RDX/RSI/R10/R11 = garbage. RDI/R8 preserved
cbu_mutex_lock_wait_asm:
    CBU_MUTEX_X86_ENDBR
    # More than one threads are waiting. Don't bother to spin.
    cmpb    $2, %al
    jae     4f

    # Spin a number of times
    xorl    %eax, %eax
    movl    $0x100, %ecx
3:  cmpl    %eax, (%rdi)
    jz      5f
    decl    %ecx
    pause
    jnz     3b

5:  movl    $1, %edx
    lock cmpxchgl    %edx, (%rdi)
    jz      9f

4:
    movl    $0x2, %edx
    xorq    %r10, %r10
    movl    $FUTEX_WAIT_PRIVATE, %esi
    cmpl    %edx, %eax
    jne     2f
1:
    movl    $__NR_futex, %eax
    syscall
2:
    movl    %edx, %eax
    xchg    %eax, (%rdi)
    test    %eax, %eax
    jne     1b
9:
    jmp        *%r8
    ud2


#elif defined __aarch64__ && defined __ARM_FEATURE_ATOMICS

#include <asm/unistd.h>
#define FUTEX_WAKE_PRIVATE 0x81
#define FUTEX_WAIT_PRIVATE 0x80

#if defined __ARM_FEATURE_BTI_DEFAULT && __ARM_FEATURE_BTI_DEFAULT
#  define CBU_MUTEX_AARCH64_BTI_JC bti jc
#else
#  define CBU_MUTEX_AARCH64_BTI_JC
#endif

    .section .text.mutex_asm,"ax",%progbits
    .p2align 4
    .globl cbu_mutex_unlock_wake_asm

    // This "function" preserves caller-saved registers other than x1, x16,
    // and x17. Input: x16 (ptr); x17 (ret).
cbu_mutex_unlock_wake_asm:
    CBU_MUTEX_AARCH64_BTI_JC
    stp     x0, x2, [sp, #-32]!
    str     x8, [sp, #16]
    mov     x0, x16
    mov     w1, #FUTEX_WAKE_PRIVATE
    mov     w2, #1
    mov     w8, #__NR_futex
    svc     #0
    ldr     x8, [sp, #16]
    ldp     x0, x2, [sp], #32
    br      x17


    .p2align 4
    .globl cbu_mutex_lock_wait_asm

    // This "function" preserves caller-saved registers other than x1, x2,
    // x16, and x17. Input: w1 (state); x16 (ptr); x17 (ret).
cbu_mutex_lock_wait_asm:
    CBU_MUTEX_AARCH64_BTI_JC
    stp     x0, x3, [sp, #-32]!
    str     x8, [sp, #16]
    mov     w2, w1

    // Spin only while unlocked-state contention has no queued waiter.
    cmp     w2, #2
    b.eq    5f
    mov     w0, #0x20
3:
    yield
    ldr     w2, [x16]
    cmp     w2, #2
    b.eq    5f
    cbnz    w2, 4f

    mov     w1, wzr
    mov     w3, #1
    casa    w1, w3, [x16]
    cbz     w1, 8f
    mov     w2, w1
    cmp     w2, #2
    b.eq    5f

4:
    subs    w0, w0, #1
    b.ne    3b

5:
    cmp     w2, #2
    b.eq    6f
    mov     w1, #1
    mov     w3, #2
    cas     w1, w3, [x16]
    cbnz    w1, 6f
    b       7f

6:
    mov     x0, x16
    mov     w1, #FUTEX_WAIT_PRIVATE
    mov     w2, #2
    mov     x3, xzr
    mov     w8, #__NR_futex
    svc     #0

7:
    mov     w1, wzr
    mov     w3, #2
    casa    w1, w3, [x16]
    cbz     w1, 8f
    mov     w2, w1
    b       5b

8:
    ldr     x8, [sp, #16]
    ldp     x0, x3, [sp], #32
    br      x17

#endif

    .section    .note.GNU-stack,"",@progbits
