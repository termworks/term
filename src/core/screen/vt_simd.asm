.arch x86_64
.abi sysv64

.section .rodata, align=32
C1F_16:
    .byte 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f
    .byte 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f, 0x1f
C7F_16:
    .byte 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f
    .byte 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f, 0x7f
C1B_16:
    .byte 0x1b, 0x1b, 0x1b, 0x1b, 0x1b, 0x1b, 0x1b, 0x1b
    .byte 0x1b, 0x1b, 0x1b, 0x1b, 0x1b, 0x1b, 0x1b, 0x1b
C18_16:
    .byte 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18
    .byte 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18
C1A_16:
    .byte 0x1a, 0x1a, 0x1a, 0x1a, 0x1a, 0x1a, 0x1a, 0x1a
    .byte 0x1a, 0x1a, 0x1a, 0x1a, 0x1a, 0x1a, 0x1a, 0x1a

.section .data, align=8
VT_AVX2_CACHED:
    .quad -1

.section .text, align=32

.export fn vt_cpuid_has_avx2() -> i64 {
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

.export fn vt_scan_ascii_sse2(buf: ptr, start: i64, max_len: i64) -> i64 {
    xor rcx, rcx
    cmp $max_len, 0
    jle .done
    add $buf, $start
    cmp $max_len, 16
    jl .scalar
    movdqa xmm6, [rip + C1F_16]
    movdqa xmm7, [rip + C7F_16]
    mov r8, $max_len
    sub r8, 16
.align 16
.loop16:
    movdqu xmm0, [$buf + rcx]
    movdqa xmm1, xmm0
    pcmpgtb xmm0, xmm6
    pcmpeqb xmm1, xmm7
    pandn xmm1, xmm0
    pmovmskb eax, xmm1
    xor eax, 0xffff
    jnz .hit16
    add rcx, 16
    cmp rcx, r8
    jle .loop16
.scalar:
    cmp rcx, $max_len
    jge .done
    movzx eax, byte ptr [$buf + rcx]
    cmp eax, 0x20
    jl .done
    cmp eax, 0x7e
    jg .done
    inc rcx
    jmp .scalar
.hit16:
    bsf eax, eax
    add rcx, rax
.done:
    mov $ret, rcx
    ret
}

.export fn vt_scan_ascii_avx2(buf: ptr, start: i64, max_len: i64) -> i64 {
    xor rcx, rcx
    cmp $max_len, 0
    jle .done
    add $buf, $start
    cmp $max_len, 32
    jl .tail16
    vpbroadcastb ymm6, [rip + C1F_16]
    vpbroadcastb ymm7, [rip + C7F_16]
    mov r8, $max_len
    sub r8, 32
.align 32
.loop32:
    vmovdqu ymm0, [$buf + rcx]
    vpcmpgtb ymm1, ymm0, ymm6
    vpcmpeqb ymm2, ymm0, ymm7
    vpandn ymm1, ymm2, ymm1
    vpmovmskb eax, ymm1
    not eax
    test eax, eax
    jnz .hit32
    add rcx, 32
    cmp rcx, r8
    jle .loop32
    vzeroupper
.tail16:
    mov r9, $max_len
    sub r9, rcx
    cmp r9, 16
    jl .scalar
    movdqa xmm6, [rip + C1F_16]
    movdqa xmm7, [rip + C7F_16]
    movdqu xmm0, [$buf + rcx]
    movdqa xmm1, xmm0
    pcmpgtb xmm0, xmm6
    pcmpeqb xmm1, xmm7
    pandn xmm1, xmm0
    pmovmskb eax, xmm1
    xor eax, 0xffff
    jnz .hit16
    add rcx, 16
.scalar:
    cmp rcx, $max_len
    jge .done
    movzx eax, byte ptr [$buf + rcx]
    cmp eax, 0x20
    jl .done
    cmp eax, 0x7e
    jg .done
    inc rcx
    jmp .scalar
.hit32:
    bsf eax, eax
    add rcx, rax
    vzeroupper
    mov $ret, rcx
    ret
.hit16:
    bsf eax, eax
    add rcx, rax
.done:
    mov $ret, rcx
    ret
}

.export fn vt_scan_ascii(buf: ptr, start: i64, max_len: i64) -> i64 {
    mov rax, [rip + VT_AVX2_CACHED]
    cmp rax, 1
    je .use_avx2
    cmp rax, 0
    je .use_sse2
    push rdi
    push rsi
    push rdx
    call @vt_cpuid_has_avx2
    pop rdx
    pop rsi
    pop rdi
    mov [rip + VT_AVX2_CACHED], rax
    test rax, rax
    jnz .use_avx2
.use_sse2:
    jmp @vt_scan_ascii_sse2
.use_avx2:
    jmp @vt_scan_ascii_avx2
}

.export fn vt_scan_apc_stop_sse2(buf: ptr, start: i64, end: i64) -> i64 {
    mov rcx, $start
    cmp rcx, $end
    jge .done
    mov r8, $end
    sub r8, 16
    cmp rcx, r8
    jg .scalar
    movdqa xmm5, [rip + C1B_16]
    movdqa xmm6, [rip + C18_16]
    movdqa xmm7, [rip + C1A_16]
.align 16
.loop16:
    movdqu xmm0, [$buf + rcx]
    movdqa xmm1, xmm0
    movdqa xmm2, xmm0
    pcmpeqb xmm0, xmm5
    pcmpeqb xmm1, xmm6
    pcmpeqb xmm2, xmm7
    por xmm0, xmm1
    por xmm0, xmm2
    pmovmskb eax, xmm0
    test eax, eax
    jnz .hit16
    add rcx, 16
    cmp rcx, r8
    jle .loop16
.scalar:
    cmp rcx, $end
    jge .done
    movzx eax, byte ptr [$buf + rcx]
    cmp eax, 27
    je .done
    cmp eax, 24
    je .done
    cmp eax, 26
    je .done
    inc rcx
    jmp .scalar
.hit16:
    bsf eax, eax
    add rcx, rax
.done:
    mov $ret, rcx
    ret
}

.export fn vt_scan_apc_stop_avx2(buf: ptr, start: i64, end: i64) -> i64 {
    mov rcx, $start
    cmp rcx, $end
    jge .done
    mov r8, $end
    sub r8, 32
    cmp rcx, r8
    jg .tail16
    vpbroadcastb ymm5, [rip + C1B_16]
    vpbroadcastb ymm6, [rip + C18_16]
    vpbroadcastb ymm7, [rip + C1A_16]
.align 32
.loop32:
    vmovdqu ymm0, [$buf + rcx]
    vpcmpeqb ymm1, ymm0, ymm5
    vpcmpeqb ymm2, ymm0, ymm6
    vpcmpeqb ymm3, ymm0, ymm7
    vpor ymm1, ymm1, ymm2
    vpor ymm1, ymm1, ymm3
    vpmovmskb eax, ymm1
    test eax, eax
    jnz .hit32
    add rcx, 32
    cmp rcx, r8
    jle .loop32
    vzeroupper
.tail16:
    mov r9, $end
    sub r9, rcx
    cmp r9, 16
    jl .scalar
    movdqa xmm5, [rip + C1B_16]
    movdqa xmm6, [rip + C18_16]
    movdqa xmm7, [rip + C1A_16]
    movdqu xmm0, [$buf + rcx]
    movdqa xmm1, xmm0
    movdqa xmm2, xmm0
    pcmpeqb xmm0, xmm5
    pcmpeqb xmm1, xmm6
    pcmpeqb xmm2, xmm7
    por xmm0, xmm1
    por xmm0, xmm2
    pmovmskb eax, xmm0
    test eax, eax
    jnz .hit16
    add rcx, 16
.scalar:
    cmp rcx, $end
    jge .done
    movzx eax, byte ptr [$buf + rcx]
    cmp eax, 27
    je .done
    cmp eax, 24
    je .done
    cmp eax, 26
    je .done
    inc rcx
    jmp .scalar
.hit32:
    bsf eax, eax
    add rcx, rax
    vzeroupper
    mov $ret, rcx
    ret
.hit16:
    bsf eax, eax
    add rcx, rax
.done:
    mov $ret, rcx
    ret
}

.export fn vt_scan_apc_stop(buf: ptr, start: i64, end: i64) -> i64 {
    mov rax, [rip + VT_AVX2_CACHED]
    cmp rax, 1
    je .use_avx2
    cmp rax, 0
    je .use_sse2
    push rdi
    push rsi
    push rdx
    call @vt_cpuid_has_avx2
    pop rdx
    pop rsi
    pop rdi
    mov [rip + VT_AVX2_CACHED], rax
    test rax, rax
    jnz .use_avx2
.use_sse2:
    jmp @vt_scan_apc_stop_sse2
.use_avx2:
    jmp @vt_scan_apc_stop_avx2
}

.export fn vt_stamp_ascii_cells_sse2(dst_cells: ptr, dst_off: i64, src_bytes: ptr, src_off: i64, count: i64, tmpl_cell: ptr) -> void {
    cmp $count, 0
    jle .done
    shl $dst_off, 5
    add $dst_cells, $dst_off
    add $src_bytes, $src_off
    movdqu xmm0, [$tmpl_cell]
    movdqu xmm1, [$tmpl_cell + 16]
    mov rcx, $count
.align 16
.loop1:
    movdqu [$dst_cells], xmm0
    movdqu [$dst_cells + 16], xmm1
    movzx eax, byte ptr [$src_bytes]
    mov dword ptr [$dst_cells], eax
    add $dst_cells, 32
    inc $src_bytes
    dec rcx
    jnz .loop1
.done:
    ret
}

.export fn vt_stamp_ascii_cells_avx2(dst_cells: ptr, dst_off: i64, src_bytes: ptr, src_off: i64, count: i64, tmpl_cell: ptr) -> void {
    cmp $count, 0
    jle .done
    shl $dst_off, 5
    add $dst_cells, $dst_off
    add $src_bytes, $src_off
    vmovdqu ymm0, [$tmpl_cell]
    mov rcx, $count
    shr rcx, 2
    test rcx, rcx
    jz .tail
.align 32
.loop4:
    vmovdqu [$dst_cells], ymm0
    movzx eax, byte ptr [$src_bytes]
    mov dword ptr [$dst_cells], eax
    vmovdqu [$dst_cells + 32], ymm0
    movzx eax, byte ptr [$src_bytes + 1]
    mov dword ptr [$dst_cells + 32], eax
    vmovdqu [$dst_cells + 64], ymm0
    movzx eax, byte ptr [$src_bytes + 2]
    mov dword ptr [$dst_cells + 64], eax
    vmovdqu [$dst_cells + 96], ymm0
    movzx eax, byte ptr [$src_bytes + 3]
    mov dword ptr [$dst_cells + 96], eax
    add $dst_cells, 128
    add $src_bytes, 4
    dec rcx
    jnz .loop4
.tail:
    and $count, 3
    jz .done_v
.loop1:
    vmovdqu [$dst_cells], ymm0
    movzx eax, byte ptr [$src_bytes]
    mov dword ptr [$dst_cells], eax
    add $dst_cells, 32
    inc $src_bytes
    dec $count
    jnz .loop1
.done_v:
    vzeroupper
.done:
    ret
}

.export fn vt_stamp_ascii_cells(dst_cells: ptr, dst_off: i64, src_bytes: ptr, src_off: i64, count: i64, tmpl_cell: ptr) -> void {
    mov rax, [rip + VT_AVX2_CACHED]
    cmp rax, 1
    je .use_avx2
    cmp rax, 0
    je .use_sse2
    push rdi
    push rsi
    push rdx
    push rcx
    push r8
    push r9
    sub rsp, 8
    call @vt_cpuid_has_avx2
    add rsp, 8
    pop r9
    pop r8
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    mov [rip + VT_AVX2_CACHED], rax
    test rax, rax
    jnz .use_avx2
.use_sse2:
    jmp @vt_stamp_ascii_cells_sse2
.use_avx2:
    jmp @vt_stamp_ascii_cells_avx2
}

.export fn vt_copy_cells_sse2(dst_cells: ptr, dst_off: i64, src_cells: ptr, src_off: i64, count: i64) -> void {
    cmp $count, 0
    jle .done
    shl $dst_off, 5
    add $dst_cells, $dst_off
    shl $src_off, 5
    add $src_cells, $src_off
    mov rcx, $count
.align 16
.loop1:
    movdqu xmm0, [$src_cells]
    movdqu xmm1, [$src_cells + 16]
    movdqu [$dst_cells], xmm0
    movdqu [$dst_cells + 16], xmm1
    add $src_cells, 32
    add $dst_cells, 32
    dec rcx
    jnz .loop1
.done:
    ret
}

.export fn vt_copy_cells_avx2(dst_cells: ptr, dst_off: i64, src_cells: ptr, src_off: i64, count: i64) -> void {
    cmp $count, 0
    jle .done
    shl $dst_off, 5
    add $dst_cells, $dst_off
    shl $src_off, 5
    add $src_cells, $src_off
    mov rcx, $count
    shr rcx, 2
    test rcx, rcx
    jz .tail
.align 32
.loop4:
    vmovdqu ymm0, [$src_cells]
    vmovdqu ymm1, [$src_cells + 32]
    vmovdqu ymm2, [$src_cells + 64]
    vmovdqu ymm3, [$src_cells + 96]
    vmovdqu [$dst_cells], ymm0
    vmovdqu [$dst_cells + 32], ymm1
    vmovdqu [$dst_cells + 64], ymm2
    vmovdqu [$dst_cells + 96], ymm3
    add $src_cells, 128
    add $dst_cells, 128
    dec rcx
    jnz .loop4
.tail:
    and $count, 3
    jz .done_v
.loop1:
    vmovdqu ymm0, [$src_cells]
    vmovdqu [$dst_cells], ymm0
    add $src_cells, 32
    add $dst_cells, 32
    dec $count
    jnz .loop1
.done_v:
    vzeroupper
.done:
    ret
}

.export fn vt_copy_cells(dst_cells: ptr, dst_off: i64, src_cells: ptr, src_off: i64, count: i64) -> void {
    mov rax, [rip + VT_AVX2_CACHED]
    cmp rax, 1
    je .use_avx2
    cmp rax, 0
    je .use_sse2
    push rdi
    push rsi
    push rdx
    push rcx
    push r8
    call @vt_cpuid_has_avx2
    pop r8
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    mov [rip + VT_AVX2_CACHED], rax
    test rax, rax
    jnz .use_avx2
.use_sse2:
    jmp @vt_copy_cells_sse2
.use_avx2:
    jmp @vt_copy_cells_avx2
}

.export fn vt_fill_cells_sse2(dst_cells: ptr, dst_off: i64, count: i64, tmpl_cell: ptr) -> void {
    cmp $count, 0
    jle .done
    shl $dst_off, 5
    add $dst_cells, $dst_off
    movdqu xmm0, [$tmpl_cell]
    movdqu xmm1, [$tmpl_cell + 16]
    mov rcx, $count
.align 16
.loop1:
    movdqu [$dst_cells], xmm0
    movdqu [$dst_cells + 16], xmm1
    add $dst_cells, 32
    dec rcx
    jnz .loop1
.done:
    ret
}

.export fn vt_fill_cells_avx2(dst_cells: ptr, dst_off: i64, count: i64, tmpl_cell: ptr) -> void {
    cmp $count, 0
    jle .done
    shl $dst_off, 5
    add $dst_cells, $dst_off
    vmovdqu ymm0, [$tmpl_cell]
    mov rcx, $count
    shr rcx, 2
    test rcx, rcx
    jz .tail
.align 32
.loop4:
    vmovdqu [$dst_cells], ymm0
    vmovdqu [$dst_cells + 32], ymm0
    vmovdqu [$dst_cells + 64], ymm0
    vmovdqu [$dst_cells + 96], ymm0
    add $dst_cells, 128
    dec rcx
    jnz .loop4
.tail:
    and $count, 3
    jz .done_v
.loop1:
    vmovdqu [$dst_cells], ymm0
    add $dst_cells, 32
    dec $count
    jnz .loop1
.done_v:
    vzeroupper
.done:
    ret
}

.export fn vt_fill_cells(dst_cells: ptr, dst_off: i64, count: i64, tmpl_cell: ptr) -> void {
    mov rax, [rip + VT_AVX2_CACHED]
    cmp rax, 1
    je .use_avx2
    cmp rax, 0
    je .use_sse2
    push rdi
    push rsi
    push rdx
    push rcx
    sub rsp, 8
    call @vt_cpuid_has_avx2
    add rsp, 8
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    mov [rip + VT_AVX2_CACHED], rax
    test rax, rax
    jnz .use_avx2
.use_sse2:
    jmp @vt_fill_cells_sse2
.use_avx2:
    jmp @vt_fill_cells_avx2
}

// Scan consecutive GridCells starting at start that are printable ASCII, cluster_id==0, and share cells[start]'s style.
.export fn vt_scan_plain_ascii_cells_sse2(cells: ptr, start: i64, count: i64) -> i64 {
    cmp $count, 0
    jle .ret0
    shl $start, 5
    add $cells, $start
    mov eax, dword ptr [$cells]
    sub eax, 32
    cmp eax, 95
    jae .ret0
    movzx eax, word ptr [$cells + 20]
    test eax, eax
    jnz .ret0
    movdqu xmm0, [$cells]
    movdqu xmm1, [$cells + 16]
    mov rcx, 1
    lea r8, [$cells + 32]
.align 16
.loop:
    cmp rcx, $count
    jge .done
    mov eax, dword ptr [r8]
    sub eax, 32
    cmp eax, 95
    jae .done
    movdqu xmm2, [r8]
    pcmpeqb xmm2, xmm0
    pmovmskb eax, xmm2
    or eax, 0x0f
    cmp eax, 0xffff
    jne .done
    movdqu xmm3, [r8 + 16]
    pcmpeqb xmm3, xmm1
    pmovmskb eax, xmm3
    cmp eax, 0xffff
    jne .done
    add r8, 32
    inc rcx
    jmp .loop
.done:
    mov $ret, rcx
    ret
.ret0:
    xor eax, eax
    ret
}

.export fn vt_scan_plain_ascii_cells_avx2(cells: ptr, start: i64, count: i64) -> i64 {
    cmp $count, 0
    jle .ret0
    shl $start, 5
    add $cells, $start
    mov eax, dword ptr [$cells]
    sub eax, 32
    cmp eax, 95
    jae .ret0
    movzx eax, word ptr [$cells + 20]
    test eax, eax
    jnz .ret0
    vmovdqu ymm0, [$cells]
    mov rcx, 1
    lea r8, [$cells + 32]
.align 32
.loop:
    cmp rcx, $count
    jge .done
    mov eax, dword ptr [r8]
    sub eax, 32
    cmp eax, 95
    jae .done
    vmovdqu ymm1, [r8]
    vpcmpeqb ymm1, ymm1, ymm0
    vpmovmskb eax, ymm1
    or eax, 0x0f
    cmp eax, -1
    jne .done
    add r8, 32
    inc rcx
    jmp .loop
.done:
    vzeroupper
    mov $ret, rcx
    ret
.ret0:
    xor eax, eax
    ret
}

.export fn vt_scan_plain_ascii_cells(cells: ptr, start: i64, count: i64) -> i64 {
    mov rax, [rip + VT_AVX2_CACHED]
    cmp rax, 1
    je .use_avx2
    cmp rax, 0
    je .use_sse2
    push rdi
    push rsi
    push rdx
    call @vt_cpuid_has_avx2
    pop rdx
    pop rsi
    pop rdi
    mov [rip + VT_AVX2_CACHED], rax
    test rax, rax
    jnz .use_avx2
.use_sse2:
    jmp @vt_scan_plain_ascii_cells_sse2
.use_avx2:
    jmp @vt_scan_plain_ascii_cells_avx2
}
