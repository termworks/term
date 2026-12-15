// Portable x86_64 SIMD kernels for GPU cell VBO diff-packing and staging row copies.
.arch x86_64
.abi sysv64

.section .data, align=8
VBO_AVX2_CACHED:
    .quad -1

.section .text, align=32

.export fn vbo_cpuid_has_avx2() -> i64 {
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

// Diff 56-byte CellInst rows against vbo_prev and pack changed entries as 32-byte GPU instances.
.export fn vbo_diff_pack_row(
    row_insts: ptr,
    vbo_prev: ptr,
    vbo_staging: ptr,
    row_inst_base: i64,
    cols: i64,
    check_prev: i64
) -> i64 {
    xor r10, r10
    test $check_prev, $check_prev
    jnz .check_cols
    mov r10, 1
.check_cols:
    cmp $cols, 0
    jle .done
    mov rax, $row_inst_base
    imul rax, 56
    add $vbo_prev, rax
    mov rax, $row_inst_base
    shl rax, 5
    add $vbo_staging, rax

    test $check_prev, $check_prev
    jz .loop_force

.align 16
.loop_diff:
    mov rax, [$row_insts]
    xor rax, [$vbo_prev]
    mov r11, [$row_insts + 8]
    xor r11, [$vbo_prev + 8]
    or rax, r11
    mov r11, [$row_insts + 16]
    xor r11, [$vbo_prev + 16]
    or rax, r11
    mov r11, [$row_insts + 24]
    xor r11, [$vbo_prev + 24]
    or rax, r11
    mov r11, [$row_insts + 32]
    xor r11, [$vbo_prev + 32]
    or rax, r11
    mov r11, [$row_insts + 40]
    xor r11, [$vbo_prev + 40]
    or rax, r11
    mov r11, [$row_insts + 48]
    xor r11, [$vbo_prev + 48]
    or rax, r11
    jz .next_diff

    movdqu xmm0, [$row_insts]
    movdqu [$vbo_prev], xmm0
    movdqu xmm1, [$row_insts + 16]
    movdqu [$vbo_prev + 16], xmm1
    movdqu xmm2, [$row_insts + 32]
    movdqu [$vbo_prev + 32], xmm2
    mov rax, [$row_insts + 48]
    mov [$vbo_prev + 48], rax

    mov eax, dword ptr [$row_insts]
    mov dword ptr [$vbo_staging], eax
    mov eax, dword ptr [$row_insts + 8]
    mov dword ptr [$vbo_staging + 4], eax
    mov eax, dword ptr [$row_insts + 16]
    mov dword ptr [$vbo_staging + 8], eax
    mov eax, dword ptr [$row_insts + 24]
    mov dword ptr [$vbo_staging + 12], eax
    mov eax, dword ptr [$row_insts + 32]
    mov dword ptr [$vbo_staging + 16], eax
    mov eax, dword ptr [$row_insts + 40]
    mov dword ptr [$vbo_staging + 20], eax
    mov eax, dword ptr [$row_insts + 48]
    mov dword ptr [$vbo_staging + 24], eax
    mov dword ptr [$vbo_staging + 28], 0
    mov r10, 1

.next_diff:
    add $row_insts, 56
    add $vbo_prev, 56
    add $vbo_staging, 32
    dec $cols
    jnz .loop_diff
    jmp .done

.align 16
.loop_force:
    movdqu xmm0, [$row_insts]
    movdqu [$vbo_prev], xmm0
    movdqu xmm1, [$row_insts + 16]
    movdqu [$vbo_prev + 16], xmm1
    movdqu xmm2, [$row_insts + 32]
    movdqu [$vbo_prev + 32], xmm2
    mov rax, [$row_insts + 48]
    mov [$vbo_prev + 48], rax

    mov eax, dword ptr [$row_insts]
    mov dword ptr [$vbo_staging], eax
    mov eax, dword ptr [$row_insts + 8]
    mov dword ptr [$vbo_staging + 4], eax
    mov eax, dword ptr [$row_insts + 16]
    mov dword ptr [$vbo_staging + 8], eax
    mov eax, dword ptr [$row_insts + 24]
    mov dword ptr [$vbo_staging + 12], eax
    mov eax, dword ptr [$row_insts + 32]
    mov dword ptr [$vbo_staging + 16], eax
    mov eax, dword ptr [$row_insts + 40]
    mov dword ptr [$vbo_staging + 20], eax
    mov eax, dword ptr [$row_insts + 48]
    mov dword ptr [$vbo_staging + 24], eax
    mov dword ptr [$vbo_staging + 28], 0

    add $row_insts, 56
    add $vbo_prev, 56
    add $vbo_staging, 32
    dec $cols
    jnz .loop_force

.done:
    mov $ret, r10
    ret
}

.export fn vbo_copy_bytes_sse2(dst: ptr, src: ptr, src_off: i64, len: i64) -> void {
    cmp $len, 0
    jle .done
    add $src, $src_off
    xor rax, rax
    mov r8, $len
    and r8, -16
    test r8, r8
    jz .tail
.align 16
.loop16:
    movdqu xmm0, [$src + rax]
    movdqu [$dst + rax], xmm0
    add rax, 16
    cmp rax, r8
    jl .loop16
.tail:
    cmp rax, $len
    jge .done
    mov dl, byte ptr [$src + rax]
    mov byte ptr [$dst + rax], dl
    inc rax
    jmp .tail
.done:
    ret
}

.export fn vbo_copy_bytes_avx2(dst: ptr, src: ptr, src_off: i64, len: i64) -> void {
    cmp $len, 0
    jle .done
    add $src, $src_off
    xor rax, rax
    mov r8, $len
    and r8, -32
    test r8, r8
    jz .tail
.align 32
.loop32:
    vmovdqu ymm0, [$src + rax]
    vmovdqu [$dst + rax], ymm0
    add rax, 32
    cmp rax, r8
    jl .loop32
.tail:
    vzeroupper
    cmp rax, $len
    jge .done
    mov dl, byte ptr [$src + rax]
    mov byte ptr [$dst + rax], dl
    inc rax
    jmp .tail
.done:
    ret
}

.export fn vbo_copy_bytes(dst: ptr, src: ptr, src_off: i64, len: i64) -> void {
    mov rax, [rip + VBO_AVX2_CACHED]
    cmp rax, 1
    je .use_avx2
    cmp rax, 0
    je .use_sse2
    push rdi
    push rsi
    push rdx
    push rcx
    sub rsp, 8
    call @vbo_cpuid_has_avx2
    add rsp, 8
    pop rcx
    pop rdx
    pop rsi
    pop rdi
    mov [rip + VBO_AVX2_CACHED], rax
    test rax, rax
    jnz .use_avx2
.use_sse2:
    jmp @vbo_copy_bytes_sse2
.use_avx2:
    jmp @vbo_copy_bytes_avx2
}
