#!/usr/bin/env python3

import errno
import fcntl
import os
import pathlib
import pty
import select
import subprocess
import sys
import termios
import time


PROMPT_TEXT = "returned ENOSPC"
BLOCK_SIZE = 4096
LOW_SPACE_BYTES = 1024


def read_until_text(fd, text, buffer, timeout_seconds):
    deadline = time.monotonic() + timeout_seconds

    while text not in buffer:
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise RuntimeError(
                f"Timed out waiting for {text!r}.\nCaptured output:\n{buffer}"
            )

        ready, _, _ = select.select([fd], [], [], remaining)
        if not ready:
            continue

        chunk = os.read(fd, 4096)
        if not chunk:
            raise RuntimeError(
                f"Process exited before emitting {text!r}.\nCaptured output:\n{buffer}"
            )
        buffer += chunk.decode("utf-8", errors="replace")

    return buffer


def fill_until_low_space(filler_path, leave_bytes):
    filler_path.parent.mkdir(parents=True, exist_ok=True)
    chunk = b"\0" * (1024 * 1024)

    with open(filler_path, "wb") as filler:
        while True:
            stats = os.statvfs(filler_path.parent)
            available = stats.f_bavail * stats.f_frsize
            if available <= leave_bytes:
                break

            to_write = min(len(chunk), available - leave_bytes)
            try:
                filler.write(chunk[:to_write])
                filler.flush()
            except OSError as exc:
                if exc.errno != errno.ENOSPC:
                    raise
                break

        os.fsync(filler.fileno())

    available = os.statvfs(filler_path.parent).f_bavail * os.statvfs(
        filler_path.parent
    ).f_frsize
    if available >= BLOCK_SIZE:
        raise RuntimeError(
            f"Expected less than {BLOCK_SIZE} bytes free before retry, found {available}"
        )


def spawn_supervisor(command):
    stdin_read_fd, stdin_write_fd = os.pipe()
    stdout_read_fd, stdout_write_fd = os.pipe()
    stderr_read_fd, stderr_write_fd = os.pipe()
    master_fd, slave_fd = pty.openpty()

    pid = os.fork()
    if pid == 0:
        try:
            os.chdir(pathlib.Path(command[0]).resolve().parent)
            os.setsid()
            fcntl.ioctl(slave_fd, termios.TIOCSCTTY, 0)

            os.dup2(stdin_read_fd, 0)
            os.dup2(stdout_write_fd, 1)
            os.dup2(stderr_write_fd, 2)

            for fd in (
                stdin_read_fd,
                stdin_write_fd,
                stdout_read_fd,
                stdout_write_fd,
                stderr_read_fd,
                stderr_write_fd,
                master_fd,
                slave_fd,
            ):
                try:
                    os.close(fd)
                except OSError:
                    pass

            os.execv(command[0], command)
        except Exception:
            os._exit(127)

    os.close(stdin_read_fd)
    os.close(stdout_write_fd)
    os.close(stderr_write_fd)
    os.close(slave_fd)

    return pid, master_fd, stdin_write_fd, stdout_read_fd, stderr_read_fd


def main():
    if len(sys.argv) != 3:
        raise SystemExit(
            "Usage: integration_stdio_retry.py <output-path> <filler-path>"
        )

    output_path = pathlib.Path(sys.argv[1])
    filler_path = pathlib.Path(sys.argv[2])
    repo_root = pathlib.Path(__file__).resolve().parents[1]

    for path in (output_path, filler_path):
        try:
            path.unlink()
        except FileNotFoundError:
            pass

    fill_until_low_space(filler_path, LOW_SPACE_BYTES)

    command = [
        str(repo_root / "enospc-retry"),
        "--",
        str(repo_root / "fixtures" / "enospc_stdio"),
        str(output_path),
    ]
    pid, master_fd, stdin_write_fd, stdout_read_fd, stderr_read_fd = spawn_supervisor(
        command
    )

    stdout_output = ""
    stderr_output = ""

    try:
        stdout_output = read_until_text(
            stdout_read_fd, "stdout-before\n", stdout_output, 20
        )
        stderr_output = read_until_text(
            stderr_read_fd, "stderr-before\n", stderr_output, 20
        )

        os.write(stdin_write_fd, b"first line\n")
        stdout_output = read_until_text(
            stdout_read_fd, "stdout-stdin1:first line\n", stdout_output, 20
        )
        stderr_output = read_until_text(
            stderr_read_fd, "stderr-stdin1:first line\n", stderr_output, 20
        )
        stderr_output = read_until_text(stderr_read_fd, PROMPT_TEXT, stderr_output, 20)

        filler_path.unlink()
        subprocess.run(["sync", "-f", str(filler_path.parent)], check=True)
        os.write(master_fd, b"\n")

        stdout_output = read_until_text(
            stdout_read_fd, "stdout-after-retry\n", stdout_output, 20
        )
        stderr_output = read_until_text(
            stderr_read_fd, "stderr-after-retry\n", stderr_output, 20
        )

        os.write(stdin_write_fd, b"second line\n")
        stdout_output = read_until_text(
            stdout_read_fd, "stdout-stdin2:second line\n", stdout_output, 20
        )
        stderr_output = read_until_text(
            stderr_read_fd, "stderr-stdin2:second line\n", stderr_output, 20
        )
        os.close(stdin_write_fd)
        stdin_write_fd = None

        _, status = os.waitpid(pid, 0)
        exit_code = os.waitstatus_to_exitcode(status)
        if exit_code != 0:
            raise RuntimeError(
                f"Expected supervisor to exit with 0, got {exit_code}.\n"
                f"Captured stdout:\n{stdout_output}\n"
                f"Captured stderr:\n{stderr_output}"
            )
    finally:
        for fd in (master_fd, stdin_write_fd, stdout_read_fd, stderr_read_fd):
            if fd is None:
                continue
            try:
                os.close(fd)
            except OSError:
                pass


if __name__ == "__main__":
    main()
