// Portable x86_64 SIMD kernels for PNG scanline unfiltering and RGBA8 pixel operations.
.arch x86_64
.abi sysv64

.section .rodata, align=32
C128_W32:
    .word 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128, 128
C255_B32:
    .byte 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255
    .byte 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255
ALPHA_MASK_32:
    .byte 3, 3, 3, 3, 7, 7, 7, 7, 11, 11, 11, 11, 15, 15, 15, 15
    .byte 3, 3, 3, 3, 7, 7, 7, 7, 11, 11, 11, 11, 15, 15, 15, 15
C255_W16:
    .word 255, 255, 255, 255, 255, 255, 255, 255

.section .data, align=8
MEDIA_AVX2_CACHED:
    .quad -1

.section .text, align=32

// Detect OS-enabled AVX2 via CPUID leaf 1 (OSXSAVE+AVX), XGETBV XCR0[2:1], and leaf 7 (AVX2).
.export fn media_cpuid_has_avx2() -> i64 {
    push rbx
    mov eax, 1
    xor ecx, ecx
    cpuid
    mov r8d, ecx
    and r8d, 0x18000000
    cmp r8d, 0x18000000
    jne .no_avx2
    xor ecx, ecx
    xgetbv
    and eax, 6
    cmp eax, 6
    jne .no_avx2
    mov eax, 7
    xor ecx, ecx
    cpuid
    test ebx, 0x20
    jz .no_avx2
    pop rbx
    mov $ret, 1
    ret
.no_avx2:
    pop rbx
    xor eax, eax
    ret
}

// Baseline SSE2 in-place PNG scanline unfilter (filters 0..4). Returns 1 on ok, 0 on invalid filter.
.export fn png_unfilter_inplace_sse2(raw: ptr, w: i64, h: i64, bpp: i64) -> i64 {
    cmp $w, 0
    jle .ret_ok_early
    cmp $h, 0
    jle .ret_ok_early
    cmp $bpp, 0
    jle .ret_ok_early

    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15

    mov r12, $raw
    mov r13, $raw
    mov r14, $w
    imul r14, $bpp
    mov r15, $bpp
    mov rbp, $h
    xor rbx, rbx

.row_loop:
    cmp rbx, rbp
    jge .done_ok
    movzx eax, byte ptr [r13]
    cmp eax, 4
    ja .bad_filter
    inc r13

    cmp eax, 0
    je .f0
    cmp eax, 1
    je .f1
    cmp eax, 2
    je .f2
    cmp eax, 3
    je .f3
    // Filter 4: Paeth
    test rbx, rbx
    jz .f1
    mov rsi, r12
    sub rsi, r14
    mov r8, r15
    cmp r8, r14
    cmovg r8, r14
    xor rcx, rcx
.f4_head:
    cmp rcx, r8
    jge .f4_body_init
    mov al, byte ptr [r13 + rcx]
    add al, byte ptr [rsi + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    jmp .f4_head
.f4_body_init:
    cmp rcx, r14
    jge .next_row
    push rbx
    push rbp
    mov r9, r12
    sub r9, r15
    mov rdi, rsi
    sub rdi, r15
.align 16
.f4_body:
    movzx eax, byte ptr [r9 + rcx]
    movzx edx, byte ptr [rsi + rcx]
    movzx r8d, byte ptr [rdi + rcx]
    mov r10d, edx
    sub r10d, r8d
    mov r11d, eax
    sub r11d, r8d
    mov ebx, r10d
    add ebx, r11d
    mov ebp, r10d
    neg ebp
    cmovl ebp, r10d
    mov r10d, ebp
    mov ebp, r11d
    neg ebp
    cmovl ebp, r11d
    mov r11d, ebp
    mov ebp, ebx
    neg ebp
    cmovl ebp, ebx
    mov ebx, ebp
    mov ebp, r8d
    cmp r11d, ebx
    cmovle ebp, edx
    cmovle ebx, r11d
    cmp r10d, ebx
    cmovle ebp, eax
    movzx eax, byte ptr [r13 + rcx]
    add eax, ebp
    mov byte ptr [r12 + rcx], al
    inc rcx
    cmp rcx, r14
    jl .f4_body
    pop rbp
    pop rbx
    jmp .next_row

.f0:
    xor rcx, rcx
    mov r8, r14
    and r8, -16
    test r8, r8
    jz .f0_tail
.align 16
.f0_v16:
    movdqu xmm0, [r13 + rcx]
    movdqu [r12 + rcx], xmm0
    add rcx, 16
    cmp rcx, r8
    jl .f0_v16
.f0_tail:
    cmp rcx, r14
    jge .next_row
    mov al, byte ptr [r13 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    jmp .f0_tail

.f1:
    mov r8, r15
    cmp r8, r14
    cmovg r8, r14
    xor rcx, rcx
.f1_head:
    cmp rcx, r8
    jge .f1_body_chk
    mov al, byte ptr [r13 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    jmp .f1_head
.f1_body_chk:
    cmp rcx, r14
    jge .next_row
    cmp r15, 4
    jne .f1_gen
    mov r8, r14
    and r8, -4
    movd xmm1, [r12]
.align 16
.f1_bpp4:
    cmp rcx, r8
    jge .f1_gen
    movd xmm0, [r13 + rcx]
    paddb xmm1, xmm0
    movd [r12 + rcx], xmm1
    add rcx, 4
    jmp .f1_bpp4
.f1_gen:
    cmp rcx, r14
    jge .next_row
    mov r9, r12
    sub r9, r15
.align 16
.f1_scalar:
    mov al, byte ptr [r13 + rcx]
    add al, byte ptr [r9 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    cmp rcx, r14
    jl .f1_scalar
    jmp .next_row

.f2:
    test rbx, rbx
    jz .f0
    mov r9, r12
    sub r9, r14
    xor rcx, rcx
    mov r8, r14
    and r8, -16
    test r8, r8
    jz .f2_tail
.align 16
.f2_v16:
    movdqu xmm0, [r13 + rcx]
    movdqu xmm1, [r9 + rcx]
    paddb xmm0, xmm1
    movdqu [r12 + rcx], xmm0
    add rcx, 16
    cmp rcx, r8
    jl .f2_v16
.f2_tail:
    cmp rcx, r14
    jge .next_row
    mov al, byte ptr [r13 + rcx]
    add al, byte ptr [r9 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    jmp .f2_tail

.f3:
    mov r8, r15
    cmp r8, r14
    cmovg r8, r14
    xor rcx, rcx
    test rbx, rbx
    jnz .f3_y_pos
.f3_y0_head:
    cmp rcx, r8
    jge .f3_y0_body_init
    mov al, byte ptr [r13 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    jmp .f3_y0_head
.f3_y0_body_init:
    cmp rcx, r14
    jge .next_row
    mov r9, r12
    sub r9, r15
.f3_y0_body:
    movzx eax, byte ptr [r9 + rcx]
    shr eax, 1
    add al, byte ptr [r13 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    cmp rcx, r14
    jl .f3_y0_body
    jmp .next_row

.f3_y_pos:
    mov rsi, r12
    sub rsi, r14
.f3_head:
    cmp rcx, r8
    jge .f3_body_chk
    movzx eax, byte ptr [rsi + rcx]
    shr eax, 1
    add al, byte ptr [r13 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    jmp .f3_head
.f3_body_chk:
    cmp rcx, r14
    jge .next_row
    cmp r15, 4
    jne .f3_gen
    mov r8, r14
    and r8, -4
    pxor xmm7, xmm7
    movd xmm1, [r12]
    punpcklbw xmm1, xmm7
.align 16
.f3_bpp4:
    cmp rcx, r8
    jge .f3_gen
    movd xmm2, [rsi + rcx]
    punpcklbw xmm2, xmm7
    paddw xmm2, xmm1
    psrlw xmm2, 1
    packuswb xmm2, xmm7
    movd xmm0, [r13 + rcx]
    paddb xmm0, xmm2
    movd [r12 + rcx], xmm0
    movdqa xmm1, xmm0
    punpcklbw xmm1, xmm7
    add rcx, 4
    jmp .f3_bpp4
.f3_gen:
    cmp rcx, r14
    jge .next_row
    mov r9, r12
    sub r9, r15
.align 16
.f3_scalar:
    movzx eax, byte ptr [r9 + rcx]
    movzx edx, byte ptr [rsi + rcx]
    add eax, edx
    shr eax, 1
    add al, byte ptr [r13 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    cmp rcx, r14
    jl .f3_scalar

.next_row:
    add r12, r14
    add r13, r14
    inc rbx
    jmp .row_loop

.done_ok:
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
.ret_ok_early:
    mov $ret, 1
    ret

.bad_filter:
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    xor eax, eax
    ret
}

// AVX2 in-place PNG scanline unfilter (32B None/Up, 4B SSE2 Sub/Avg, branchless cmov Paeth).
.export fn png_unfilter_inplace_avx2(raw: ptr, w: i64, h: i64, bpp: i64) -> i64 {
    cmp $w, 0
    jle .ret_ok_early
    cmp $h, 0
    jle .ret_ok_early
    cmp $bpp, 0
    jle .ret_ok_early

    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15

    mov r12, $raw
    mov r13, $raw
    mov r14, $w
    imul r14, $bpp
    mov r15, $bpp
    mov rbp, $h
    xor rbx, rbx

.row_loop:
    cmp rbx, rbp
    jge .done_ok
    movzx eax, byte ptr [r13]
    cmp eax, 4
    ja .bad_filter
    inc r13

    cmp eax, 0
    je .f0
    cmp eax, 1
    je .f1
    cmp eax, 2
    je .f2
    cmp eax, 3
    je .f3
    test rbx, rbx
    jz .f1
    mov rsi, r12
    sub rsi, r14
    mov r8, r15
    cmp r8, r14
    cmovg r8, r14
    xor rcx, rcx
.f4_head:
    cmp rcx, r8
    jge .f4_body_init
    mov al, byte ptr [r13 + rcx]
    add al, byte ptr [rsi + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    jmp .f4_head
.f4_body_init:
    cmp rcx, r14
    jge .next_row
    push rbx
    push rbp
    mov r9, r12
    sub r9, r15
    mov rdi, rsi
    sub rdi, r15
.align 16
.f4_body:
    movzx eax, byte ptr [r9 + rcx]
    movzx edx, byte ptr [rsi + rcx]
    movzx r8d, byte ptr [rdi + rcx]
    mov r10d, edx
    sub r10d, r8d
    mov r11d, eax
    sub r11d, r8d
    mov ebx, r10d
    add ebx, r11d
    mov ebp, r10d
    neg ebp
    cmovl ebp, r10d
    mov r10d, ebp
    mov ebp, r11d
    neg ebp
    cmovl ebp, r11d
    mov r11d, ebp
    mov ebp, ebx
    neg ebp
    cmovl ebp, ebx
    mov ebx, ebp
    mov ebp, r8d
    cmp r11d, ebx
    cmovle ebp, edx
    cmovle ebx, r11d
    cmp r10d, ebx
    cmovle ebp, eax
    movzx eax, byte ptr [r13 + rcx]
    add eax, ebp
    mov byte ptr [r12 + rcx], al
    inc rcx
    cmp rcx, r14
    jl .f4_body
    pop rbp
    pop rbx
    jmp .next_row

.f0:
    xor rcx, rcx
    mov r8, r14
    and r8, -32
    test r8, r8
    jz .f0_tail
.align 32
.f0_v32:
    vmovdqu ymm0, [r13 + rcx]
    vmovdqu [r12 + rcx], ymm0
    add rcx, 32
    cmp rcx, r8
    jl .f0_v32
.f0_tail:
    cmp rcx, r14
    jge .next_row
    mov al, byte ptr [r13 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    jmp .f0_tail

.f1:
    mov r8, r15
    cmp r8, r14
    cmovg r8, r14
    xor rcx, rcx
.f1_head:
    cmp rcx, r8
    jge .f1_body_chk
    mov al, byte ptr [r13 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    jmp .f1_head
.f1_body_chk:
    cmp rcx, r14
    jge .next_row
    cmp r15, 4
    jne .f1_gen
    mov r8, r14
    and r8, -4
    vzeroupper
    movd xmm1, [r12]
.align 16
.f1_bpp4:
    cmp rcx, r8
    jge .f1_gen
    movd xmm0, [r13 + rcx]
    paddb xmm1, xmm0
    movd [r12 + rcx], xmm1
    add rcx, 4
    jmp .f1_bpp4
.f1_gen:
    cmp rcx, r14
    jge .next_row
    mov r9, r12
    sub r9, r15
.align 16
.f1_scalar:
    mov al, byte ptr [r13 + rcx]
    add al, byte ptr [r9 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    cmp rcx, r14
    jl .f1_scalar
    jmp .next_row

.f2:
    test rbx, rbx
    jz .f0
    mov r9, r12
    sub r9, r14
    xor rcx, rcx
    mov r8, r14
    and r8, -32
    test r8, r8
    jz .f2_tail
.align 32
.f2_v32:
    vmovdqu ymm0, [r13 + rcx]
    vmovdqu ymm1, [r9 + rcx]
    vpaddb ymm0, ymm0, ymm1
    vmovdqu [r12 + rcx], ymm0
    add rcx, 32
    cmp rcx, r8
    jl .f2_v32
.f2_tail:
    cmp rcx, r14
    jge .next_row
    mov al, byte ptr [r13 + rcx]
    add al, byte ptr [r9 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    jmp .f2_tail

.f3:
    mov r8, r15
    cmp r8, r14
    cmovg r8, r14
    xor rcx, rcx
    test rbx, rbx
    jnz .f3_y_pos
.f3_y0_head:
    cmp rcx, r8
    jge .f3_y0_body_init
    mov al, byte ptr [r13 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    jmp .f3_y0_head
.f3_y0_body_init:
    cmp rcx, r14
    jge .next_row
    mov r9, r12
    sub r9, r15
.f3_y0_body:
    movzx eax, byte ptr [r9 + rcx]
    shr eax, 1
    add al, byte ptr [r13 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    cmp rcx, r14
    jl .f3_y0_body
    jmp .next_row

.f3_y_pos:
    mov rsi, r12
    sub rsi, r14
.f3_head:
    cmp rcx, r8
    jge .f3_body_chk
    movzx eax, byte ptr [rsi + rcx]
    shr eax, 1
    add al, byte ptr [r13 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    jmp .f3_head
.f3_body_chk:
    cmp rcx, r14
    jge .next_row
    cmp r15, 4
    jne .f3_gen
    mov r8, r14
    and r8, -4
    vzeroupper
    pxor xmm7, xmm7
    movd xmm1, [r12]
    punpcklbw xmm1, xmm7
.align 16
.f3_bpp4:
    cmp rcx, r8
    jge .f3_gen
    movd xmm2, [rsi + rcx]
    punpcklbw xmm2, xmm7
    paddw xmm2, xmm1
    psrlw xmm2, 1
    packuswb xmm2, xmm7
    movd xmm0, [r13 + rcx]
    paddb xmm0, xmm2
    movd [r12 + rcx], xmm0
    movdqa xmm1, xmm0
    punpcklbw xmm1, xmm7
    add rcx, 4
    jmp .f3_bpp4
.f3_gen:
    cmp rcx, r14
    jge .next_row
    mov r9, r12
    sub r9, r15
.align 16
.f3_scalar:
    movzx eax, byte ptr [r9 + rcx]
    movzx edx, byte ptr [rsi + rcx]
    add eax, edx
    shr eax, 1
    add al, byte ptr [r13 + rcx]
    mov byte ptr [r12 + rcx], al
    inc rcx
    cmp rcx, r14
    jl .f3_scalar

.next_row:
    add r12, r14
    add r13, r14
    inc rbx
    jmp .row_loop

.done_ok:
    vzeroupper
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
.ret_ok_early:
    mov $ret, 1
    ret

.bad_filter:
    vzeroupper
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    xor eax, eax
    ret
}

// Auto-dispatching PNG scanline unfilter (cached CPUID+XGETBV).
.export fn png_unfilter_inplace_simd(raw: ptr, w: i64, h: i64, bpp: i64) -> i64 {
    mov rax, [rip + MEDIA_AVX2_CACHED]
    cmp rax, 1
    je .use_avx2
    cmp rax, 0
    je .use_sse2
    push rdi
    push rsi
    push rdx
    push rcx
    sub rsp, 8
    call @media_cpuid_has_avx2
    add rsp, 8
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    mov [rip + MEDIA_AVX2_CACHED], rax
    test rax, rax
    jnz .use_avx2
.use_sse2:
    jmp @png_unfilter_inplace_sse2
.use_avx2:
    jmp @png_unfilter_inplace_avx2
}

// Baseline SSE2 premultiplied RGBA8888 alpha blend: dst = min(255, src + ((dst * (255 - src_a) + 128) >> 8)).
.export fn media_blend_premul_rgba_sse2(dst: ptr, src: ptr, pixels: i64) -> void {
    pxor xmm7, xmm7
    movdqa xmm6, [rip + C255_W16]
    movdqa xmm5, [rip + C128_W32]
    xor rcx, rcx
    mov r8, $pixels
    and r8, -4
    test r8, r8
    jz .scalar
.align 16
.loop4:
    movdqu xmm0, [$src + rcx * 4]
    movdqu xmm1, [$dst + rcx * 4]
    movdqa xmm2, xmm0
    punpcklbw xmm2, xmm7
    movdqa xmm3, xmm1
    punpcklbw xmm3, xmm7
    pshuflw xmm4, xmm2, 0xff
    pshufhw xmm4, xmm4, 0xff
    movdqa xmm8, xmm6
    psubw xmm8, xmm4
    pmullw xmm3, xmm8
    paddw xmm3, xmm5
    psrlw xmm3, 8
    paddw xmm3, xmm2
    movdqa xmm2, xmm0
    punpckhbw xmm2, xmm7
    movdqa xmm4, xmm1
    punpckhbw xmm4, xmm7
    pshuflw xmm8, xmm2, 0xff
    pshufhw xmm8, xmm8, 0xff
    movdqa xmm9, xmm6
    psubw xmm9, xmm8
    pmullw xmm4, xmm9
    paddw xmm4, xmm5
    psrlw xmm4, 8
    paddw xmm4, xmm2
    packuswb xmm3, xmm4
    movdqu [$dst + rcx * 4], xmm3
    add rcx, 4
    cmp rcx, r8
    jl .loop4
.scalar:
    cmp rcx, $pixels
    jge .done
    movd xmm0, [$src + rcx * 4]
    movd xmm1, [$dst + rcx * 4]
    punpcklbw xmm0, xmm7
    punpcklbw xmm1, xmm7
    pshuflw xmm4, xmm0, 0xff
    movdqa xmm8, xmm6
    psubw xmm8, xmm4
    pmullw xmm1, xmm8
    paddw xmm1, xmm5
    psrlw xmm1, 8
    paddw xmm1, xmm0
    packuswb xmm1, xmm1
    movd [$dst + rcx * 4], xmm1
    inc rcx
    jmp .scalar
.done:
    ret
}

// AVX2 8-pixel/iter premultiplied RGBA8888 alpha blend.
.export fn media_blend_premul_rgba_avx2(dst: ptr, src: ptr, pixels: i64) -> void {
    vpxor ymm7, ymm7, ymm7
    vmovdqa ymm6, [rip + ALPHA_MASK_32]
    vmovdqa ymm5, [rip + C255_B32]
    vmovdqa ymm4, [rip + C128_W32]
    xor rcx, rcx
    mov r8, $pixels
    and r8, -8
    test r8, r8
    jz .tail
.align 32
.loop8:
    vmovdqu ymm0, [$src + rcx * 4]
    vmovdqu ymm1, [$dst + rcx * 4]
    vpshufb ymm2, ymm0, ymm6
    vpsubb ymm2, ymm5, ymm2
    vpunpcklbw ymm3, ymm1, ymm7
    vpunpcklbw ymm8, ymm2, ymm7
    vpunpcklbw ymm9, ymm0, ymm7
    vpmullw ymm3, ymm3, ymm8
    vpaddw ymm3, ymm3, ymm4
    vpsrlw ymm3, ymm3, 8
    vpaddw ymm3, ymm3, ymm9
    vpunpckhbw ymm10, ymm1, ymm7
    vpunpckhbw ymm11, ymm2, ymm7
    vpunpckhbw ymm12, ymm0, ymm7
    vpmullw ymm10, ymm10, ymm11
    vpaddw ymm10, ymm10, ymm4
    vpsrlw ymm10, ymm10, 8
    vpaddw ymm10, ymm10, ymm12
    vpackuswb ymm3, ymm3, ymm10
    vmovdqu [$dst + rcx * 4], ymm3
    add rcx, 8
    cmp rcx, r8
    jl .loop8
.tail:
    vzeroupper
    cmp rcx, $pixels
    jge .done
    lea $dst, [$dst + rcx * 4]
    lea $src, [$src + rcx * 4]
    sub $pixels, rcx
    jmp @media_blend_premul_rgba_sse2
.done:
    ret
}

// Auto-dispatching premultiplied RGBA8888 alpha blend.
.export fn media_blend_premul_rgba(dst: ptr, src: ptr, pixels: i64) -> void {
    mov rax, [rip + MEDIA_AVX2_CACHED]
    cmp rax, 1
    je .use_avx2
    cmp rax, 0
    je .use_sse2
    push rdi
    push rsi
    push rdx
    call @media_cpuid_has_avx2
    pop rdx
    pop rsi
    pop rdi
    mov [rip + MEDIA_AVX2_CACHED], rax
    test rax, rax
    jnz .use_avx2
.use_sse2:
    jmp @media_blend_premul_rgba_sse2
.use_avx2:
    jmp @media_blend_premul_rgba_avx2
}

// Baseline SSE2 constant-color alpha blend over opaque RGBA8 row (exact (s*a + d*(255-a) + 127) / 255, A=255).
.export fn media_blend_solid_rgba_row_sse2(dst: ptr, dst_off: i64, count_px: i64, rgba_u32: i64) -> void {
    cmp $count_px, 0
    jle .done
    add $dst, $dst_off
    mov rax, $rgba_u32
    mov r8d, eax
    shr r8d, 24
    and r8d, 255
    test r8d, r8d
    jz .done
    cmp r8d, 255
    jae .opaque

    // Build 8-byte lane templates on stack: src_term = [sr*a+128, sg*a+128, sb*a+128, 65153], inv = [255-a, 255-a, 255-a, 0]
    sub rsp, 32
    mov r9d, eax
    and r9d, 255
    imul r9d, r8d
    add r9d, 128
    mov word ptr [rsp], r9w
    mov word ptr [rsp + 8], r9w

    mov r9d, eax
    shr r9d, 8
    and r9d, 255
    imul r9d, r8d
    add r9d, 128
    mov word ptr [rsp + 2], r9w
    mov word ptr [rsp + 10], r9w

    mov r9d, eax
    shr r9d, 16
    and r9d, 255
    imul r9d, r8d
    add r9d, 128
    mov word ptr [rsp + 4], r9w
    mov word ptr [rsp + 12], r9w

    mov r9d, 65153
    mov word ptr [rsp + 6], r9w
    mov word ptr [rsp + 14], r9w

    mov r10d, 255
    sub r10d, r8d
    mov word ptr [rsp + 16], r10w
    mov word ptr [rsp + 18], r10w
    mov word ptr [rsp + 20], r10w
    mov word ptr [rsp + 22], 0
    mov word ptr [rsp + 24], r10w
    mov word ptr [rsp + 26], r10w
    mov word ptr [rsp + 28], r10w
    mov word ptr [rsp + 30], 0

    movdqu xmm5, [rsp]
    movdqu xmm6, [rsp + 16]
    pxor xmm7, xmm7
    add rsp, 32

    xor rcx, rcx
    mov r8, $count_px
    and r8, -4
    test r8, r8
    jz .scalar
.align 16
.loop4:
    movdqu xmm0, [$dst + rcx * 4]
    movdqa xmm1, xmm0
    punpcklbw xmm1, xmm7
    pmullw xmm1, xmm6
    paddw xmm1, xmm5
    movdqa xmm2, xmm1
    psrlw xmm2, 8
    paddw xmm1, xmm2
    psrlw xmm1, 8
    punpckhbw xmm0, xmm7
    pmullw xmm0, xmm6
    paddw xmm0, xmm5
    movdqa xmm3, xmm0
    psrlw xmm3, 8
    paddw xmm0, xmm3
    psrlw xmm0, 8
    packuswb xmm1, xmm0
    movdqu [$dst + rcx * 4], xmm1
    add rcx, 4
    cmp rcx, r8
    jl .loop4
.scalar:
    cmp rcx, $count_px
    jge .done
    movd xmm0, [$dst + rcx * 4]
    punpcklbw xmm0, xmm7
    pmullw xmm0, xmm6
    paddw xmm0, xmm5
    movdqa xmm2, xmm0
    psrlw xmm2, 8
    paddw xmm0, xmm2
    psrlw xmm0, 8
    packuswb xmm0, xmm0
    movd [$dst + rcx * 4], xmm0
    inc rcx
    jmp .scalar

.opaque:
    or eax, -16777216
    sub rsp, 16
    mov dword ptr [rsp], eax
    mov dword ptr [rsp + 4], eax
    mov dword ptr [rsp + 8], eax
    mov dword ptr [rsp + 12], eax
    movdqu xmm0, [rsp]
    add rsp, 16
    xor rcx, rcx
    mov r8, $count_px
    and r8, -4
    test r8, r8
    jz .op_tail
.align 16
.op_loop4:
    movdqu [$dst + rcx * 4], xmm0
    add rcx, 4
    cmp rcx, r8
    jl .op_loop4
.op_tail:
    cmp rcx, $count_px
    jge .done
    mov dword ptr [$dst + rcx * 4], eax
    inc rcx
    jmp .op_tail
.done:
    ret
}

// AVX2 8-pixel/iter constant-color alpha blend over opaque RGBA8 row.
.export fn media_blend_solid_rgba_row_avx2(dst: ptr, dst_off: i64, count_px: i64, rgba_u32: i64) -> void {
    cmp $count_px, 0
    jle .done
    add $dst, $dst_off
    mov rax, $rgba_u32
    mov r8d, eax
    shr r8d, 24
    and r8d, 255
    test r8d, r8d
    jz .done
    cmp r8d, 255
    jae .opaque

    sub rsp, 64
    mov r9d, eax
    and r9d, 255
    imul r9d, r8d
    add r9d, 128
    mov word ptr [rsp], r9w
    mov word ptr [rsp + 8], r9w
    mov word ptr [rsp + 16], r9w
    mov word ptr [rsp + 24], r9w

    mov r9d, eax
    shr r9d, 8
    and r9d, 255
    imul r9d, r8d
    add r9d, 128
    mov word ptr [rsp + 2], r9w
    mov word ptr [rsp + 10], r9w
    mov word ptr [rsp + 18], r9w
    mov word ptr [rsp + 26], r9w

    mov r9d, eax
    shr r9d, 16
    and r9d, 255
    imul r9d, r8d
    add r9d, 128
    mov word ptr [rsp + 4], r9w
    mov word ptr [rsp + 12], r9w
    mov word ptr [rsp + 20], r9w
    mov word ptr [rsp + 28], r9w

    mov r9d, 65153
    mov word ptr [rsp + 6], r9w
    mov word ptr [rsp + 14], r9w
    mov word ptr [rsp + 22], r9w
    mov word ptr [rsp + 30], r9w

    mov r10d, 255
    sub r10d, r8d
    mov word ptr [rsp + 32], r10w
    mov word ptr [rsp + 34], r10w
    mov word ptr [rsp + 36], r10w
    mov word ptr [rsp + 38], 0
    mov word ptr [rsp + 40], r10w
    mov word ptr [rsp + 42], r10w
    mov word ptr [rsp + 44], r10w
    mov word ptr [rsp + 46], 0
    mov word ptr [rsp + 48], r10w
    mov word ptr [rsp + 50], r10w
    mov word ptr [rsp + 52], r10w
    mov word ptr [rsp + 54], 0
    mov word ptr [rsp + 56], r10w
    mov word ptr [rsp + 58], r10w
    mov word ptr [rsp + 60], r10w
    mov word ptr [rsp + 62], 0

    vmovdqu ymm5, [rsp]
    vmovdqu ymm6, [rsp + 32]
    vpxor ymm7, ymm7, ymm7
    add rsp, 64

    xor r11, r11
    mov r8, $count_px
    and r8, -8
    test r8, r8
    jz .tail
.align 32
.loop8:
    vmovdqu ymm0, [$dst + r11 * 4]
    vpunpcklbw ymm1, ymm0, ymm7
    vpmullw ymm1, ymm1, ymm6
    vpaddw ymm1, ymm1, ymm5
    vpsrlw ymm2, ymm1, 8
    vpaddw ymm1, ymm1, ymm2
    vpsrlw ymm1, ymm1, 8
    vpunpckhbw ymm3, ymm0, ymm7
    vpmullw ymm3, ymm3, ymm6
    vpaddw ymm3, ymm3, ymm5
    vpsrlw ymm4, ymm3, 8
    vpaddw ymm3, ymm3, ymm4
    vpsrlw ymm3, ymm3, 8
    vpackuswb ymm1, ymm1, ymm3
    vmovdqu [$dst + r11 * 4], ymm1
    add r11, 8
    cmp r11, r8
    jl .loop8
.tail:
    vzeroupper
    cmp r11, $count_px
    jge .done
    lea rdi, [$dst + r11 * 4]
    xor rsi, rsi
    sub $count_px, r11
    jmp @media_blend_solid_rgba_row_sse2

.opaque:
    or eax, -16777216
    movd xmm0, eax
    vpbroadcastd ymm0, xmm0
    xor rcx, rcx
    mov r8, $count_px
    and r8, -8
    test r8, r8
    jz .op_tail
.align 32
.op_loop8:
    vmovdqu [$dst + rcx * 4], ymm0
    add rcx, 8
    cmp rcx, r8
    jl .op_loop8
.op_tail:
    vzeroupper
    cmp rcx, $count_px
    jge .done
.op_scalar:
    cmp rcx, $count_px
    jge .done
    mov dword ptr [$dst + rcx * 4], eax
    inc rcx
    jmp .op_scalar
.done:
    ret
}

// Auto-dispatching constant-color alpha blend over opaque RGBA8 row.
.export fn media_blend_solid_rgba_row(dst: ptr, dst_off: i64, count_px: i64, rgba_u32: i64) -> void {
    mov rax, [rip + MEDIA_AVX2_CACHED]
    cmp rax, 1
    je .use_avx2
    cmp rax, 0
    je .use_sse2
    push rdi
    push rsi
    push rdx
    push rcx
    sub rsp, 8
    call @media_cpuid_has_avx2
    add rsp, 8
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    mov [rip + MEDIA_AVX2_CACHED], rax
    test rax, rax
    jnz .use_avx2
.use_sse2:
    jmp @media_blend_solid_rgba_row_sse2
.use_avx2:
    jmp @media_blend_solid_rgba_row_avx2
}

// Fast non-overlapping byte copy for RGBA row blits (SSE2 16B / AVX2 32B).
.export fn media_copy_bytes_sse2(dst: ptr, dst_off: i64, src: ptr, src_off: i64, len: i64) -> void {
    cmp $len, 0
    jle .done
    add $dst, $dst_off
    add $src, $src_off
    xor rcx, rcx
    mov r9, $len
    and r9, -16
    test r9, r9
    jz .tail
.align 16
.loop16:
    movdqu xmm0, [$src + rcx]
    movdqu [$dst + rcx], xmm0
    add rcx, 16
    cmp rcx, r9
    jl .loop16
.tail:
    cmp rcx, $len
    jge .done
    mov al, byte ptr [$src + rcx]
    mov byte ptr [$dst + rcx], al
    inc rcx
    jmp .tail
.done:
    ret
}

.export fn media_copy_bytes_avx2(dst: ptr, dst_off: i64, src: ptr, src_off: i64, len: i64) -> void {
    cmp $len, 0
    jle .done
    add $dst, $dst_off
    add $src, $src_off
    xor rcx, rcx
    mov r9, $len
    and r9, -32
    test r9, r9
    jz .tail
.align 32
.loop32:
    vmovdqu ymm0, [$src + rcx]
    vmovdqu [$dst + rcx], ymm0
    add rcx, 32
    cmp rcx, r9
    jl .loop32
.tail:
    vzeroupper
    cmp rcx, $len
    jge .done
    mov al, byte ptr [$src + rcx]
    mov byte ptr [$dst + rcx], al
    inc rcx
    jmp .tail
.done:
    ret
}

.export fn media_copy_bytes(dst: ptr, dst_off: i64, src: ptr, src_off: i64, len: i64) -> void {
    mov rax, [rip + MEDIA_AVX2_CACHED]
    cmp rax, 1
    je .use_avx2
    cmp rax, 0
    je .use_sse2
    push rdi
    push rsi
    push rdx
    push rcx
    push r8
    call @media_cpuid_has_avx2
    pop r8
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    mov [rip + MEDIA_AVX2_CACHED], rax
    test rax, rax
    jnz .use_avx2
.use_sse2:
    jmp @media_copy_bytes_sse2
.use_avx2:
    jmp @media_copy_bytes_avx2
}
