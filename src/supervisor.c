#define _POSIX_C_SOURCE 200809L

#include "supervisor.h"

#include "arch.h"
#include "util.h"

#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ptrace.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

enum operator_action {
    OPERATOR_RETRY,
    OPERATOR_CONTINUE,
    OPERATOR_TERMINATE,
};

struct supervisor_state {
    pid_t child;
    FILE *operator_input;
};

static void ptrace_or_die(enum __ptrace_request request, pid_t child, void *addr,
                          void *data, const char *context) {
    errno = 0;
    if (ptrace(request, child, addr, data) == -1) {
        fatal_errno(context);
    }
}

static void waitpid_or_die(pid_t child, int *status, int options,
                           const char *context) {
    if (waitpid(child, status, options) == -1) {
        fatal_errno(context);
    }
}

static pid_t spawn_child(char *const argv[]) {
    pid_t child = fork();

    if (child == -1) {
        fatal_errno("fork");
    }

    if (child == 0) {
        if (ptrace(PTRACE_TRACEME, 0, NULL, NULL) == -1) {
            perror("ptrace(PTRACE_TRACEME)");
            _exit(127);
        }
        raise(SIGSTOP);
        execvp(argv[0], argv);
        perror("execvp");
        _exit(127);
    }

    return child;
}

static FILE *get_operator_input(struct supervisor_state *state) {
    if (state->operator_input == NULL) {
        state->operator_input = fopen("/dev/tty", "r");
        if (state->operator_input == NULL) {
            fatal_errno("open /dev/tty");
        }
    }

    return state->operator_input;
}

static void close_operator_input(struct supervisor_state *state) {
    if (state->operator_input != NULL) {
        fclose(state->operator_input);
        state->operator_input = NULL;
    }
}

static enum operator_action prompt_operator(struct supervisor_state *state,
                                            long syscall_nr) {
    char line[32];
    FILE *operator_input = get_operator_input(state);
    const char *syscall_name = arch_syscall_name(syscall_nr);

    for (;;) {
        if (syscall_name != NULL) {
            fprintf(stderr,
                    "\n[enospc-retry] pid %ld: syscall %s (%ld) returned ENOSPC\n"
                    "[enospc-retry] Free space, then choose: "
                    "[Enter]/[r]etry, [c]ontinue, [k]ill: ",
                    (long) state->child, syscall_name, syscall_nr);
        } else {
            fprintf(stderr,
                    "\n[enospc-retry] pid %ld: syscall %ld returned ENOSPC\n"
                    "[enospc-retry] Free space, then choose: "
                    "[Enter]/[r]etry, [c]ontinue, [k]ill: ",
                    (long) state->child, syscall_nr);
        }
        fflush(stderr);

        if (fgets(line, sizeof(line), operator_input) == NULL) {
            if (feof(operator_input)) {
                return OPERATOR_TERMINATE;
            }
            clearerr(operator_input);
            warn_errno("fgets(/dev/tty)");
            continue;
        }

        switch (line[0]) {
        case '\n':
        case '\0':
        case 'r':
        case 'R':
            return OPERATOR_RETRY;
        case 'c':
        case 'C':
            return OPERATOR_CONTINUE;
        case 'k':
        case 'K':
            return OPERATOR_TERMINATE;
        default:
            fprintf(stderr, "[enospc-retry] Press Enter to retry, or enter r, c, or k.\n");
            break;
        }
    }
}

static void set_child_registers(pid_t child, const arch_regs *regs) {
    errno = 0;
    if (arch_set_regs(child, regs) == -1) {
        fatal_errno("set child registers");
    }
}

static void get_child_registers(pid_t child, arch_regs *regs) {
    errno = 0;
    if (arch_get_regs(child, regs) == -1) {
        fatal_errno("get child registers");
    }
}

static int handle_enospc_stop(struct supervisor_state *state,
                              const arch_regs *entry_regs,
                              const arch_regs *exit_regs,
                              bool *expecting_syscall_entry) {
    arch_regs retry_regs = *entry_regs;
    enum operator_action action =
            prompt_operator(state, arch_syscall_number(exit_regs));

    switch (action) {
    case OPERATOR_RETRY:
        arch_prepare_syscall_retry(&retry_regs);
        set_child_registers(state->child, &retry_regs);
        *expecting_syscall_entry = true;
        break;
    case OPERATOR_CONTINUE:
        *expecting_syscall_entry = true;
        break;
    case OPERATOR_TERMINATE:
        if (kill(state->child, SIGKILL) == -1) {
            fatal_errno("kill(SIGKILL)");
        }
        return 0;
    }

    return 1;
}

static int handle_child_exit_status(int status) {
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    if (WIFSIGNALED(status)) {
        int signal_number = WTERMSIG(status);
        fprintf(stderr, "[enospc-retry] child terminated by signal %d\n",
                signal_number);
        return 128 + signal_number;
    }
    fatal_message("unexpected wait status: 0x%x", status);
    return EXIT_FAILURE;
}

int supervise_child(const struct cli_options *options) {
    struct supervisor_state state = {
        .child = spawn_child(options->child_argv),
        .operator_input = NULL,
    };
    int status;
    int rc;
    bool expecting_syscall_entry = true;
    int pending_signal = 0;
    arch_regs syscall_entry_regs;
    bool have_syscall_entry_regs = false;

    waitpid_or_die(state.child, &status, 0, "waitpid for initial stop");
    if (!WIFSTOPPED(status) || WSTOPSIG(status) != SIGSTOP) {
        fatal_message("child did not stop itself before exec");
    }

    ptrace_or_die(PTRACE_SETOPTIONS, state.child, NULL,
                  (void *) (uintptr_t) (PTRACE_O_TRACESYSGOOD | PTRACE_O_EXITKILL),
                  "ptrace(PTRACE_SETOPTIONS)");

    for (;;) {
        ptrace_or_die(PTRACE_SYSCALL, state.child, NULL,
                      (void *) (uintptr_t) pending_signal,
                      "ptrace(PTRACE_SYSCALL)");
        pending_signal = 0;

        waitpid_or_die(state.child, &status, 0, "waitpid during tracing");

        if (WIFEXITED(status) || WIFSIGNALED(status)) {
            rc = handle_child_exit_status(status);
            break;
        }

        if (!WIFSTOPPED(status)) {
            fatal_message("child returned unexpected non-stop state");
        }

        if (WSTOPSIG(status) == (SIGTRAP | 0x80)) {
            arch_regs regs;

            get_child_registers(state.child, &regs);

            if (expecting_syscall_entry) {
                syscall_entry_regs = regs;
                have_syscall_entry_regs = true;
                expecting_syscall_entry = false;
                continue;
            }

            expecting_syscall_entry = true;
            if (have_syscall_entry_regs && arch_is_enospc(&regs) &&
                !handle_enospc_stop(&state, &syscall_entry_regs, &regs,
                                    &expecting_syscall_entry)) {
                waitpid_or_die(state.child, &status, 0, "waitpid for child termination");
                rc = handle_child_exit_status(status);
                break;
            }
            continue;
        }

        if (WSTOPSIG(status) == SIGTRAP) {
            continue;
        }

        pending_signal = WSTOPSIG(status);
    }

    close_operator_input(&state);
    return rc;
}
