#ifndef ARCH_H
#define ARCH_H

#include <stdbool.h>
#include <sys/types.h>

#if defined(__x86_64__)
#include <sys/user.h>
typedef struct user_regs_struct arch_regs;
#elif defined(__aarch64__)
#include <stdint.h>
struct arch_aarch64_regs {
    uint64_t regs[31];
    uint64_t sp;
    uint64_t pc;
    uint64_t pstate;
};
typedef struct arch_aarch64_regs arch_regs;
#else
#error "Unsupported architecture: only x86_64 and arm64 are supported"
#endif

const char *arch_name(void);
int arch_get_regs(pid_t child, arch_regs *regs);
int arch_set_regs(pid_t child, const arch_regs *regs);
const char *arch_syscall_name(long syscall_nr);
long arch_syscall_number(const arch_regs *regs);
long arch_syscall_result(const arch_regs *regs);
bool arch_is_enospc(const arch_regs *regs);
void arch_prepare_syscall_retry(arch_regs *regs);

#endif
