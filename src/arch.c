#include "arch.h"

#include <elf.h>
#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <sys/syscall.h>
#include <sys/ptrace.h>
#include <sys/uio.h>

const char *arch_name(void) {
#if defined(__x86_64__)
    return "x86_64";
#elif defined(__aarch64__)
    return "arm64";
#endif
}

int arch_get_regs(pid_t child, arch_regs *regs) {
#if defined(__x86_64__)
    return ptrace(PTRACE_GETREGS, child, NULL, regs);
#elif defined(__aarch64__)
    struct iovec iov = {
        .iov_base = regs,
        .iov_len = sizeof(*regs),
    };

    return ptrace(PTRACE_GETREGSET, child, (void *) (uintptr_t) NT_PRSTATUS, &iov);
#endif
}

int arch_set_regs(pid_t child, const arch_regs *regs) {
#if defined(__x86_64__)
    return ptrace(PTRACE_SETREGS, child, NULL, (void *) regs);
#elif defined(__aarch64__)
    struct iovec iov = {
        .iov_base = (void *) regs,
        .iov_len = sizeof(*regs),
    };

    return ptrace(PTRACE_SETREGSET, child, (void *) (uintptr_t) NT_PRSTATUS, &iov);
#endif
}

const char *arch_syscall_name(long syscall_nr) {
    switch (syscall_nr) {
#ifdef __NR_open
    case __NR_open:
        return "open";
#endif
#ifdef __NR_openat
    case __NR_openat:
        return "openat";
#endif
#ifdef __NR_openat2
    case __NR_openat2:
        return "openat2";
#endif
#ifdef __NR_creat
    case __NR_creat:
        return "creat";
#endif
#ifdef __NR_close
    case __NR_close:
        return "close";
#endif
#ifdef __NR_read
    case __NR_read:
        return "read";
#endif
#ifdef __NR_readv
    case __NR_readv:
        return "readv";
#endif
#ifdef __NR_pread64
    case __NR_pread64:
        return "pread64";
#endif
#ifdef __NR_preadv
    case __NR_preadv:
        return "preadv";
#endif
#ifdef __NR_preadv2
    case __NR_preadv2:
        return "preadv2";
#endif
#ifdef __NR_write
    case __NR_write:
        return "write";
#endif
#ifdef __NR_writev
    case __NR_writev:
        return "writev";
#endif
#ifdef __NR_pwrite64
    case __NR_pwrite64:
        return "pwrite64";
#endif
#ifdef __NR_pwritev
    case __NR_pwritev:
        return "pwritev";
#endif
#ifdef __NR_pwritev2
    case __NR_pwritev2:
        return "pwritev2";
#endif
#ifdef __NR_lseek
    case __NR_lseek:
        return "lseek";
#endif
#ifdef __NR_truncate
    case __NR_truncate:
        return "truncate";
#endif
#ifdef __NR_ftruncate
    case __NR_ftruncate:
        return "ftruncate";
#endif
#ifdef __NR_fallocate
    case __NR_fallocate:
        return "fallocate";
#endif
#ifdef __NR_fsync
    case __NR_fsync:
        return "fsync";
#endif
#ifdef __NR_fdatasync
    case __NR_fdatasync:
        return "fdatasync";
#endif
#ifdef __NR_sendfile
    case __NR_sendfile:
        return "sendfile";
#endif
#ifdef __NR_copy_file_range
    case __NR_copy_file_range:
        return "copy_file_range";
#endif
#ifdef __NR_splice
    case __NR_splice:
        return "splice";
#endif
#ifdef __NR_link
    case __NR_link:
        return "link";
#endif
#ifdef __NR_linkat
    case __NR_linkat:
        return "linkat";
#endif
#ifdef __NR_unlink
    case __NR_unlink:
        return "unlink";
#endif
#ifdef __NR_unlinkat
    case __NR_unlinkat:
        return "unlinkat";
#endif
#ifdef __NR_rename
    case __NR_rename:
        return "rename";
#endif
#ifdef __NR_renameat
    case __NR_renameat:
        return "renameat";
#endif
#ifdef __NR_renameat2
    case __NR_renameat2:
        return "renameat2";
#endif
#ifdef __NR_mkdir
    case __NR_mkdir:
        return "mkdir";
#endif
#ifdef __NR_mkdirat
    case __NR_mkdirat:
        return "mkdirat";
#endif
#ifdef __NR_symlink
    case __NR_symlink:
        return "symlink";
#endif
#ifdef __NR_symlinkat
    case __NR_symlinkat:
        return "symlinkat";
#endif
#ifdef __NR_mknod
    case __NR_mknod:
        return "mknod";
#endif
#ifdef __NR_mknodat
    case __NR_mknodat:
        return "mknodat";
#endif
    default:
        return NULL;
    }
}

long arch_syscall_number(const arch_regs *regs) {
#if defined(__x86_64__)
    return (long) regs->orig_rax;
#elif defined(__aarch64__)
    return (long) regs->regs[8];
#endif
}

long arch_syscall_result(const arch_regs *regs) {
#if defined(__x86_64__)
    return (long) regs->rax;
#elif defined(__aarch64__)
    return (long) regs->regs[0];
#endif
}

bool arch_is_enospc(const arch_regs *regs) {
    return arch_syscall_result(regs) == -ENOSPC;
}

void arch_prepare_syscall_retry(arch_regs *regs) {
#if defined(__x86_64__)
    regs->rax = regs->orig_rax;
    regs->rip -= 2;
#elif defined(__aarch64__)
    regs->pc -= 4;
#endif
}
