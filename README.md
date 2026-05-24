# enospc-retry

`enospc-retry` is a small Linux supervisor that traces a child process with `ptrace`, intercepts syscalls that return `ENOSPC`, and lets an operator retry them after freeing space.

## Status

- Linux only
- x86_64 and arm64
- `ptrace` only
- interactive operator prompt

## Build

```sh
make
```

## Test

```sh
make test
```

The integration test is Linux-only. It mounts a small loopback ext4 filesystem,
fills it to `ENOSPC`, and drives the interactive retry prompt through a
controlling TTY. It also verifies that a traced child's stdin, stdout, and
stderr still work when operator input is read from `/dev/tty`. If you are
already root, run it with `SUDO=` to skip `sudo`.

## Usage

```sh
./enospc-retry [options] <program> [args...]
```

Options:

- `-h`, `--help`: show usage
- `--`: force the end of `enospc-retry` options before the child command, if desired

The traced program inherits the privileges that `enospc-retry` itself was started
with. Running the supervisor under `sudo` therefore runs the traced command as
root too, for example:

```sh
sudo ~/bin/enospc-retry btrfs restore /dev/sdX /restore-dir
```

Use `--` when you want to be explicit or when the child command's arguments
could otherwise be mistaken for `enospc-retry` options:

```sh
sudo ~/bin/enospc-retry -- btrfs restore -vi /dev/sdX /restore-dir
```

## How it works

1. The supervisor forks.
2. The child calls `PTRACE_TRACEME`, stops itself, and then `execvp`s the target program.
3. The supervisor resumes the child with `PTRACE_SYSCALL`, which stops the child on syscall entry and exit.
4. On syscall-exit stops, the supervisor reads registers and checks whether the return value is `-ENOSPC`.
5. When `ENOSPC` is seen, the supervisor prompts for one of:
   - retry the syscall (Enter or `r`)
   - continue without retry
   - terminate the child
6. Retry restores the saved syscall-entry register state, rewinds the instruction pointer to the syscall instruction, and resumes the child.

## Notes

- The retry logic is architecture-specific: x86_64 rewinds `RIP` by 2 bytes and arm64 rewinds `PC` by 4 bytes.
- Not every failing syscall is equally safe to replay. The first implementation is intentionally minimal and leaves policy decisions to the operator.
- The child is already paused at the ptrace stop when the operator is prompted, so no extra stop signal is needed.
- Operator commands are read from `/dev/tty`, so the traced program's stdin can remain dedicated to the child process.
- The prompt includes the child pid and syscall name when the current architecture exposes a known Linux syscall number.

## Fixture

The repository includes `fixtures/enospc_write.c`, a tiny helper that writes to a file in a loop until `write(2)` fails. Run it inside a deliberately full filesystem to exercise the supervisor manually.
