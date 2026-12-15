.arch x86_64
.abi sysv64

.section .rodata, align=32
B64_MASK_0F:
    .byte 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f
    .byte 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f
    .byte 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f
    .byte 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f, 0x0f
B64_LUT_HI:
    .byte 0x10, 0x10, 0x01, 0x02, 0x04, 0x08, 0x04, 0x08
    .byte 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10
    .byte 0x10, 0x10, 0x01, 0x02, 0x04, 0x08, 0x04, 0x08
    .byte 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10
B64_LUT_LO:
    .byte 0x15, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11
    .byte 0x11, 0x11, 0x13, 0x1a, 0x1b, 0x1b, 0x1b, 0x1a
    .byte 0x15, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11
    .byte 0x11, 0x11, 0x13, 0x1a, 0x1b, 0x1b, 0x1b, 0x1a
B64_LUT_DELTA:
    .byte 0x00, 0x00, 0x13, 0x04, 0xbf, 0xbf, 0xb9, 0xb9
    .byte 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
    .byte 0x00, 0x00, 0x13, 0x04, 0xbf, 0xbf, 0xb9, 0xb9
    .byte 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
B64_C2F_32:
    .byte 0x2f, 0x2f, 0x2f, 0x2f, 0x2f, 0x2f, 0x2f, 0x2f
    .byte 0x2f, 0x2f, 0x2f, 0x2f, 0x2f, 0x2f, 0x2f, 0x2f
    .byte 0x2f, 0x2f, 0x2f, 0x2f, 0x2f, 0x2f, 0x2f, 0x2f
    .byte 0x2f, 0x2f, 0x2f, 0x2f, 0x2f, 0x2f, 0x2f, 0x2f
B64_C03_32:
    .byte 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03
    .byte 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03
    .byte 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03
    .byte 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03, 0x03
B64_PACK_SHUF:
    .byte 0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14, 0x80, 0x80, 0x80, 0x80
    .byte 0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14, 0x80, 0x80, 0x80, 0x80
B64_M_A:
    .long 0x0000003f, 0x0000003f, 0x0000003f, 0x0000003f
    .long 0x0000003f, 0x0000003f, 0x0000003f, 0x0000003f
B64_M_BH:
    .long 0x00003000, 0x00003000, 0x00003000, 0x00003000
    .long 0x00003000, 0x00003000, 0x00003000, 0x00003000
B64_M_BL:
    .long 0x00000f00, 0x00000f00, 0x00000f00, 0x00000f00
    .long 0x00000f00, 0x00000f00, 0x00000f00, 0x00000f00
B64_M_CH:
    .long 0x003c0000, 0x003c0000, 0x003c0000, 0x003c0000
    .long 0x003c0000, 0x003c0000, 0x003c0000, 0x003c0000
B64_M_CL:
    .long 0x00030000, 0x00030000, 0x00030000, 0x00030000
    .long 0x00030000, 0x00030000, 0x00030000, 0x00030000
B64_M_D:
    .long 0x3f000000, 0x3f000000, 0x3f000000, 0x3f000000
    .long 0x3f000000, 0x3f000000, 0x3f000000, 0x3f000000
B64_SCALAR_LUT:
    .byte 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
    .byte 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
    .byte 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 62,   0xff, 0xff, 0xff, 63
    .byte 52,   53,   54,   55,   56,   57,   58,   59,   60,   61,   0xff, 0xff, 0xff, 0xff, 0xff, 0xff
    .byte 0xff, 0,    1,    2,    3,    4,    5,    6,    7,    8,    9,    10,   11,   12,   13,   14
    .byte 15,   16,   17,   18,   19,   20,   21,   22,   23,   24,   25,   0xff, 0xff, 0xff, 0xff, 0xff
    .byte 0xff, 26,   27,   28,   29,   30,   31,   32,   33,   34,   35,   36,   37,   38,   39,   40
    .byte 41,   42,   43,   44,   45,   46,   47,   48,   49,   50,   51,   0xff, 0xff, 0xff, 0xff, 0xff
    .byte 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
    .byte 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
    .byte 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
    .byte 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
    .byte 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
    .byte 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
    .byte 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff
    .byte 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff

.section .data, align=8
B64_AVX2_CACHED:
    .quad -1

.section .text, align=32

.export fn b64_cpuid_has_avx2() -> i64 {
    push rbx
    mov eax, 1
    xor ecx, ecx
    cpuid
    and ecx, 0x18000000
    cmp ecx, 0x18000000
    jne .no
    xor ecx, ecx
    xgetbv
    and eax, 6
    cmp eax, 6
    jne .no
    mov eax, 7
    xor ecx, ecx
    cpuid
    bt ebx, 5
    jnc .no
    mov $ret, 1
    pop rbx
    ret
.no:
    xor $ret, $ret
    pop rbx
    ret
}

.export fn b64_scan_valid_scalar(src: ptr, src_off: i64, src_end: i64) -> i64 {
    xor rcx, rcx
    mov r8, $src_end
    sub r8, $src_off
    cmp r8, 0
    jle .done
    add $src, $src_off
    lea r9, [rip + B64_SCALAR_LUT]
.align 16
.loop1:
    cmp rcx, r8
    jge .done
    movzx eax, byte ptr [$src + rcx]
    movzx edx, byte ptr [r9 + rax]
    cmp edx, 64
    jge .done
    inc rcx
    jmp .loop1
.done:
    mov $ret, rcx
    ret
}

.export fn b64_scan_valid_avx2(src: ptr, src_off: i64, src_end: i64) -> i64 {
    xor rcx, rcx
    mov r8, $src_end
    sub r8, $src_off
    cmp r8, 0
    jle .done
    add $src, $src_off
    cmp r8, 32
    jl .scalar
    vmovdqa ymm5, [rip + B64_MASK_0F]
    vmovdqa ymm6, [rip + B64_LUT_LO]
    vmovdqa ymm7, [rip + B64_LUT_HI]
    vpxor ymm8, ymm8, ymm8
    mov r9, r8
    sub r9, 32
.align 32
.loop32:
    vmovdqu ymm0, [$src + rcx]
    vpand ymm1, ymm0, ymm5
    vpsrld ymm2, ymm0, 4
    vpand ymm2, ymm2, ymm5
    vpshufb ymm3, ymm6, ymm1
    vpshufb ymm4, ymm7, ymm2
    vpand ymm3, ymm3, ymm4
    vpcmpeqb ymm3, ymm3, ymm8
    vpmovmskb eax, ymm3
    not eax
    test eax, eax
    jnz .hit32
    add rcx, 32
    cmp rcx, r9
    jle .loop32
    vzeroupper
.scalar:
    lea r9, [rip + B64_SCALAR_LUT]
.loop1:
    cmp rcx, r8
    jge .done
    movzx eax, byte ptr [$src + rcx]
    movzx edx, byte ptr [r9 + rax]
    cmp edx, 64
    jge .done
    inc rcx
    jmp .loop1
.hit32:
    bsf eax, eax
    add rcx, rax
    vzeroupper
.done:
    mov $ret, rcx
    ret
}

.export fn b64_scan_valid(src: ptr, src_off: i64, src_end: i64) -> i64 {
    mov rax, [rip + B64_AVX2_CACHED]
    cmp rax, 1
    je .use_avx2
    cmp rax, 0
    je .use_scalar
    push rdi
    push rsi
    push rdx
    call @b64_cpuid_has_avx2
    pop rdx
    pop rsi
    pop rdi
    mov [rip + B64_AVX2_CACHED], rax
    test rax, rax
    jnz .use_avx2
.use_scalar:
    jmp @b64_scan_valid_scalar
.use_avx2:
    jmp @b64_scan_valid_avx2
}

.export fn b64_decode_scalar(src: ptr, src_off: i64, src_end: i64, dst: ptr, dst_off: i64) -> i64 {
    push rbx
    push r12
    mov r9, $src_end
    sub r9, $src_off
    cmp r9, 4
    jl .ret_zero
    add $src, $src_off
    add $dst, $dst_off
    mov rsi, $dst
    lea r11, [rip + B64_SCALAR_LUT]
    xor r10, r10
    mov r8, r9
    sub r8, 4
.align 16
.loop4:
    movzx eax, byte ptr [rdi]
    movzx eax, byte ptr [r11 + rax]
    movzx ebx, byte ptr [rdi + 1]
    movzx ebx, byte ptr [r11 + rbx]
    movzx edx, byte ptr [rdi + 2]
    movzx edx, byte ptr [r11 + rdx]
    movzx r12d, byte ptr [rdi + 3]
    movzx r12d, byte ptr [r11 + r12]
    mov ecx, eax
    or ecx, ebx
    or ecx, edx
    or ecx, r12d
    test ecx, 0x80
    jnz .done
    shl eax, 18
    shl ebx, 12
    shl edx, 6
    or eax, ebx
    or eax, edx
    or eax, r12d
    mov ecx, eax
    shr ecx, 16
    mov byte ptr [rsi], cl
    mov ecx, eax
    shr ecx, 8
    mov byte ptr [rsi + 1], cl
    mov byte ptr [rsi + 2], al
    add rdi, 4
    add rsi, 3
    add r10, 4
    cmp r10, r8
    jle .loop4
.done:
    mov $ret, r10
    pop r12
    pop rbx
    ret
.ret_zero:
    xor $ret, $ret
    pop r12
    pop rbx
    ret
}

.export fn b64_decode_avx2(src: ptr, src_off: i64, src_end: i64, dst: ptr, dst_off: i64) -> i64 {
    push rbx
    push r12
    mov r9, $src_end
    sub r9, $src_off
    cmp r9, 4
    jl .ret_zero
    add $src, $src_off
    add $dst, $dst_off
    mov rsi, $dst
    xor r10, r10
    cmp r9, 40
    jl .scalar_prep
    vmovdqa ymm5, [rip + B64_MASK_0F]
    vmovdqa ymm6, [rip + B64_LUT_LO]
    vmovdqa ymm7, [rip + B64_LUT_HI]
    vmovdqa ymm8, [rip + B64_LUT_DELTA]
    vmovdqa ymm9, [rip + B64_C2F_32]
    vmovdqa ymm10, [rip + B64_C03_32]
    vmovdqa ymm11, [rip + B64_PACK_SHUF]
    vpxor ymm12, ymm12, ymm12
    mov r8, r9
    sub r8, 40
.align 32
.loop32:
    vmovdqu ymm0, [rdi]
    vpand ymm1, ymm0, ymm5
    vpsrld ymm2, ymm0, 4
    vpand ymm2, ymm2, ymm5
    vpshufb ymm3, ymm6, ymm1
    vpshufb ymm4, ymm7, ymm2
    vpand ymm3, ymm3, ymm4
    vpcmpeqb ymm3, ymm3, ymm12
    vpmovmskb eax, ymm3
    cmp eax, -1
    jne .exit_avx2
    vpshufb ymm3, ymm8, ymm2
    vpcmpeqb ymm4, ymm0, ymm9
    vpand ymm4, ymm4, ymm10
    vpsubb ymm3, ymm3, ymm4
    vpaddb ymm0, ymm0, ymm3
    vpand ymm1, ymm0, [rip + B64_M_A]
    vpslld ymm1, ymm1, 2
    vpand ymm2, ymm0, [rip + B64_M_BH]
    vpsrld ymm2, ymm2, 12
    vpor ymm1, ymm1, ymm2
    vpand ymm2, ymm0, [rip + B64_M_BL]
    vpslld ymm2, ymm2, 4
    vpor ymm1, ymm1, ymm2
    vpand ymm2, ymm0, [rip + B64_M_CH]
    vpsrld ymm2, ymm2, 10
    vpor ymm1, ymm1, ymm2
    vpand ymm2, ymm0, [rip + B64_M_CL]
    vpslld ymm2, ymm2, 6
    vpor ymm1, ymm1, ymm2
    vpand ymm2, ymm0, [rip + B64_M_D]
    vpsrld ymm2, ymm2, 8
    vpor ymm1, ymm1, ymm2
    vpshufb ymm1, ymm1, ymm11
    vmovdqu [rsi], xmm1
    vextractf128 xmm2, ymm1, 1
    vmovdqu [rsi + 12], xmm2
    add rdi, 32
    add rsi, 24
    add r10, 32
    cmp r10, r8
    jle .loop32
.exit_avx2:
    vzeroupper
.scalar_prep:
    mov r8, r9
    sub r8, 4
    cmp r10, r8
    jg .done
    lea r11, [rip + B64_SCALAR_LUT]
.align 16
.loop4:
    movzx eax, byte ptr [rdi]
    movzx eax, byte ptr [r11 + rax]
    movzx ebx, byte ptr [rdi + 1]
    movzx ebx, byte ptr [r11 + rbx]
    movzx edx, byte ptr [rdi + 2]
    movzx edx, byte ptr [r11 + rdx]
    movzx r12d, byte ptr [rdi + 3]
    movzx r12d, byte ptr [r11 + r12]
    mov ecx, eax
    or ecx, ebx
    or ecx, edx
    or ecx, r12d
    test ecx, 0x80
    jnz .done
    shl eax, 18
    shl ebx, 12
    shl edx, 6
    or eax, ebx
    or eax, edx
    or eax, r12d
    mov ecx, eax
    shr ecx, 16
    mov byte ptr [rsi], cl
    mov ecx, eax
    shr ecx, 8
    mov byte ptr [rsi + 1], cl
    mov byte ptr [rsi + 2], al
    add rdi, 4
    add rsi, 3
    add r10, 4
    cmp r10, r8
    jle .loop4
.done:
    mov $ret, r10
    pop r12
    pop rbx
    ret
.ret_zero:
    xor $ret, $ret
    pop r12
    pop rbx
    ret
}

.export fn b64_decode_fast(src: ptr, src_off: i64, src_end: i64, dst: ptr, dst_off: i64) -> i64 {
    mov rax, [rip + B64_AVX2_CACHED]
    cmp rax, 1
    je .use_avx2
    cmp rax, 0
    je .use_scalar
    push rdi
    push rsi
    push rdx
    push rcx
    push r8
    call @b64_cpuid_has_avx2
    pop r8
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    mov [rip + B64_AVX2_CACHED], rax
    test rax, rax
    jnz .use_avx2
.use_scalar:
    jmp @b64_decode_scalar
.use_avx2:
    jmp @b64_decode_avx2
}
