/*
 * Nelva - SSE4.2 Gain Kernel (x86_64)
 */
.text
.global nelva_gain_sse42
.type nelva_gain_sse42, @function
nelva_gain_sse42:
    test %rsi, %rsi
    jz .done_sse

    shufps $0, %xmm0, %xmm0      # Broadcast gain to all 4 floats
    xor %rax, %rax
    
    mov %rsi, %rcx
    and $-4, %rcx                # rcx = frames & ~3

.loop4:
    cmp %rcx, %rax
    jge .tail_sse

    movups (%rdi, %rax, 4), %xmm1
    mulps  %xmm0, %xmm1
    movups %xmm1, (%rdi, %rax, 4)

    add $4, %rax
    jmp .loop4

.tail_sse:
    cmp %rsi, %rax
    jge .done_sse

.loop1_sse:
    movss (%rdi, %rax, 4), %xmm1
    mulss %xmm0, %xmm1
    movss %xmm1, (%rdi, %rax, 4)
    inc %rax
    cmp %rsi, %rax
    jl .loop1_sse

.done_sse:
    ret
.size nelva_gain_sse42, .-nelva_gain_sse42