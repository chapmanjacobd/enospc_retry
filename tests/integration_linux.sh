#!/bin/sh

set -eu

if [ "$(uname -s)" != "Linux" ]; then
    echo "integration test requires Linux" >&2
    exit 1
fi

for tool in mkfs.ext4 mount umount python3 sync truncate dd id; do
    if ! command -v "$tool" >/dev/null 2>&1; then
        echo "missing required tool: $tool" >&2
        exit 1
    fi
done

SUDO=${SUDO:-sudo}
if [ "$(id -u)" -eq 0 ]; then
    SUDO=
fi

run_privileged() {
    if [ -n "$SUDO" ]; then
        "$SUDO" "$@"
    else
        "$@"
    fi
}

if [ -n "$SUDO" ] && ! "$SUDO" -n true >/dev/null 2>&1; then
    echo "integration test requires passwordless sudo or SUDO= when already root" >&2
    exit 1
fi

ROOT_DIR=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
TMP_DIR=$(mktemp -d)
IMAGE_PATH=$TMP_DIR/enospc-retry.img
MOUNT_DIR=$TMP_DIR/mnt
RESERVE_PATH=$MOUNT_DIR/reserve.bin
OUTPUT_PATH=$MOUNT_DIR/output.bin
STDIO_OUTPUT_PATH=$MOUNT_DIR/stdio-output.bin
FILLER_PATH=$MOUNT_DIR/filler.bin
ID_BIN=$(command -v id)
MOUNTED=0

cleanup() {
    if [ "$MOUNTED" -eq 1 ]; then
        run_privileged umount "$MOUNT_DIR"
    fi
    rm -rf "$TMP_DIR"
}

trap cleanup EXIT INT TERM HUP

mkdir -p "$MOUNT_DIR"
if [ "$(run_privileged "$ROOT_DIR/enospc-retry" "$ID_BIN" -u)" != "0" ]; then
    echo "expected enospc-retry child to inherit root privileges under sudo" >&2
    exit 1
fi
truncate -s 64M "$IMAGE_PATH"
mkfs.ext4 -F -q "$IMAGE_PATH"
run_privileged mount -o loop "$IMAGE_PATH" "$MOUNT_DIR"
MOUNTED=1
run_privileged chown "$(id -u):$(id -g)" "$MOUNT_DIR"
dd if=/dev/zero of="$RESERVE_PATH" bs=1M count=44 status=none

cd "$ROOT_DIR"
python3 ./tests/integration_enospc_retry.py "$OUTPUT_PATH" "$RESERVE_PATH"
rm -f "$OUTPUT_PATH" "$RESERVE_PATH"
sync -f "$MOUNT_DIR"
python3 ./tests/integration_stdio_retry.py "$STDIO_OUTPUT_PATH" "$FILLER_PATH"
