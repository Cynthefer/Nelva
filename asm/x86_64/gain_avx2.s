/*
 * Nelva - AVX2 Gain Kernel (x86_64)
 * void nelva_gain_avx2(f32 *buffer, nelva_size_t frames, f32 gain)
 * rdi = buffer, rsi = frames, xmm0 = gain
 */
.text
.global nelva_gain_avx2
.type nelva_gain_avx2, @function
nelva_gain_avx2:
    test %rsi, %rsi
    jz .done

    vbroadcastss %xmm0, %ymm0    # Broadcast gain to all 8 floats
    xor %rax, %rax               # i = 0
    
    mov %rsi, %rcx
    and $-8, %rcx                # rcx = frames & ~7 (loop limit for 8 floats)

.loop8:
    cmp %rcx, %rax
    jge .tail

    vmovups (%rdi, %rax, 4), %ymm1  # Load 8 floats
    vmulps  %ymm0, %ymm1, %ymm1     # Multiply by gain
    vmovups %ymm1, (%rdi, %rax, 4)  # Store

    add $8, %rax
    jmp .loop8

.tail:
    # Handle remaining frames (0 to 7) using scalar math
    cmp %rsi, %rax
    jge .done

.loop1:
    vmovss (%rdi, %rax, 4), %xmm1
    vmulss %xmm0, %xmm1, %xmm1
    vmovss %xmm1, (%rdi, %rax, 4)
    inc %rax
    cmp %rsi, %rax
    jl .loop1

.done:
    vzeroupper
    ret
.size nelva_gain_avx2, .-nelva_gain_avx2