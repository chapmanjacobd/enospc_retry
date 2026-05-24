#!/usr/bin/env python3

import errno
import os
import pathlib
import pty
import select
import sys
import time


PROMPT_TEXT = "returned ENOSPC"


def read_until_count(fd, text, count, buffer, timeout_seconds):
    deadline = time.monotonic() + timeout_seconds

    while buffer.count(text) < count:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise RuntimeError(
                f"Timed out waiting for {count} occurrences of {text!r}.\n"
                f"Captured output:\n{buffer}"
            )

        ready, _, _ = select.select([fd], [], [], remaining)
        if not ready:
            continue

        try:
            chunk = os.read(fd, 4096)
        except OSError as exc:
            if exc.errno == errno.EIO:
                raise RuntimeError(
                    f"Process exited before emitting {count} occurrences of {text!r}.\n"
                    f"Captured output:\n{buffer}"
                ) from exc
            raise
        if not chunk:
            raise RuntimeError(
                f"Process exited before emitting {count} occurrences of {text!r}.\n"
                f"Captured output:\n{buffer}"
            )
        buffer += chunk.decode("utf-8", errors="replace")

    return buffer


def main():
    if len(sys.argv) != 3:
        raise SystemExit(
            "Usage: integration_enospc_retry.py <output-path> <reserve-path>"
        )

    output_path = sys.argv[1]
    reserve_path = sys.argv[2]
    repo_root = pathlib.Path(__file__).resolve().parents[1]
    command = [
        str(repo_root / "enospc-retry"),
        "--",
        str(repo_root / "fixtures" / "enospc_write"),
        output_path,
    ]

    child_pid, master_fd = pty.fork()
    if child_pid == 0:
        os.chdir(repo_root)
        os.execv(command[0], command)

    output = ""
    output = read_until_count(master_fd, PROMPT_TEXT, 1, output, 20)
    if "syscall write (" not in output:
        raise RuntimeError(f"Expected syscall name in prompt.\nCaptured output:\n{output}")
    if "[enospc-retry] pid " not in output:
        raise RuntimeError(f"Expected pid context in prompt.\nCaptured output:\n{output}")

    os.unlink(reserve_path)
    os.sync()
    os.write(master_fd, b"\n")

    output = read_until_count(master_fd, PROMPT_TEXT, 2, output, 20)
    os.write(master_fd, b"k\n")

    _, status = os.waitpid(child_pid, 0)
    exit_code = os.waitstatus_to_exitcode(status)
    if exit_code != 137:
        raise RuntimeError(
            f"Expected supervisor to exit with 137 after kill action, got {exit_code}.\n"
            f"Captured output:\n{output}"
        )


if __name__ == "__main__":
    main()
