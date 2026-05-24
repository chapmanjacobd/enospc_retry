#include "arch.h"

#include <elf.h>
#include <errno.h>
#include <stddef.h>
#include <string.h>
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
    regs->rip -= 2;
#elif defined(__aarch64__)
    regs->pc -= 4;
#endif
}
