// Direct Linux x86_64 io_uring syscall and ring-memory primitives (zero liburing dependency).
.arch x86_64
.abi sysv64

.section .text, align=16

// int io_uring_setup(u32 entries, struct io_uring_params *p) -> ring_fd or -errno
.export fn uring_sys_setup(entries: i64, params_ptr: ptr) -> i64 {
    mov eax, 425
    .byte 0x0f, 0x05
    ret
}

// int io_uring_enter(u32 fd, u32 to_submit, u32 min_complete, u32 flags) -> submitted or -errno
.export fn uring_sys_enter(ring_fd: i64, to_submit: i64, min_complete: i64, flags: i64) -> i64 {
    mov r10, rcx
    xor r8, r8
    xor r9, r9
    mov eax, 426
    .byte 0x0f, 0x05
    ret
}

// void *mmap(NULL, size, PROT_READ|PROT_WRITE, MAP_SHARED|MAP_POPULATE, fd, offset)
.export fn uring_sys_mmap(ring_fd: i64, size: i64, offset: i64) -> i64 {
    mov r9, rdx
    mov r8, rdi
    mov r10d, 0x8001
    mov edx, 3
    xor edi, edi
    mov eax, 9
    .byte 0x0f, 0x05
    ret
}

// int munmap(void *addr, size_t len)
.export fn uring_sys_munmap(addr: i64, size: i64) -> i64 {
    mov eax, 11
    .byte 0x0f, 0x05
    ret
}

// int close(int fd)
.export fn uring_sys_close(fd: i64) -> i64 {
    mov eax, 3
    .byte 0x0f, 0x05
    ret
}

// Load unsigned 32-bit word from ring memory (x86_64 TSO acquire semantics).
.export fn uring_load_u32(base: i64, offset: i64) -> i64 {
    mov eax, dword ptr [rdi + rsi]
    ret
}

// Store 32-bit word to ring memory (x86_64 TSO release semantics).
.export fn uring_store_u32(base: i64, offset: i64, val: i64) -> i64 {
    mov dword ptr [rdi + rsi], edx
    xor eax, eax
    ret
}

// Fill one 64-byte struct io_uring_sqe for IORING_OP_READ (opcode=22) at sqes_base + idx*64.
// args: rdi=sqes_base, rsi=idx, rdx=fd, rcx=buf_ptr, r8=len_and_flags, r9=user_data
// len_and_flags packs: low 32 bits = len, bit 32 = IOSQE_IO_LINK (flags=4).
.export fn uring_prep_read_sqe(
    sqes_base: i64,
    idx: i64,
    fd: i64,
    buf_ptr: ptr,
    len_and_flags: i64,
    user_data: i64
) -> i64 {
    shl rsi, 6
    add rdi, rsi
    xor rax, rax
    mov [rdi + 0], rax
    mov [rdi + 8], rax
    mov [rdi + 16], rax
    mov [rdi + 24], rax
    mov [rdi + 32], rax
    mov [rdi + 40], rax
    mov [rdi + 48], rax
    mov [rdi + 56], rax
    mov byte ptr [rdi + 0], 22
    mov rax, r8
    shr rax, 32
    mov byte ptr [rdi + 1], al
    mov dword ptr [rdi + 4], edx
    mov rax, -1
    mov [rdi + 8], rax
    mov [rdi + 16], rcx
    mov dword ptr [rdi + 24], r8d
    mov [rdi + 32], r9
    xor eax, eax
    ret
}

// Check if fd is immediately readable or hung up via non-blocking poll(fd, POLLIN, 0).
// Returns >0 if POLLIN|POLLHUP|POLLERR, 0 if not ready, <0 on error.
.export fn uring_sys_poll_readable(fd: i64) -> i64 {
    sub rsp, 16
    mov dword ptr [rsp + 0], edi
    mov word ptr [rsp + 4], 1
    mov word ptr [rsp + 6], 0
    mov rdi, rsp
    mov rsi, 1
    xor rdx, rdx
    mov eax, 7
    .byte 0x0f, 0x05
    add rsp, 16
    ret
}

// Fill one 64-byte struct io_uring_sqe for IORING_OP_LINK_TIMEOUT (opcode=15).
// args: rdi=sqes_base, rsi=idx, rdx=ts_ptr (struct __kernel_timespec { tv_sec, tv_nsec }), rcx=user_data
.export fn uring_prep_link_timeout_sqe(
    sqes_base: i64,
    idx: i64,
    ts_ptr: ptr,
    user_data: i64
) -> i64 {
    shl rsi, 6
    add rdi, rsi
    xor rax, rax
    mov [rdi + 0], rax
    mov [rdi + 8], rax
    mov [rdi + 16], rax
    mov [rdi + 24], rax
    mov [rdi + 32], rax
    mov [rdi + 40], rax
    mov [rdi + 48], rax
    mov [rdi + 56], rax
    mov byte ptr [rdi + 0], 15
    mov [rdi + 16], rdx
    mov dword ptr [rdi + 24], 1
    mov [rdi + 32], rcx
    xor eax, eax
    ret
}

// Read one 16-byte struct io_uring_cqe at cqes_base + idx*16.
// Writes [user_data, sign_extended_res] to out_i64_2 (two i64 values).
.export fn uring_read_cqe(cqes_base: i64, idx: i64, out_pair: ptr) -> i64 {
    shl rsi, 4
    add rdi, rsi
    mov rax, [rdi + 0]
    mov [rdx + 0], rax
    movsxd rax, dword ptr [rdi + 8]
    mov [rdx + 8], rax
    ret
}
