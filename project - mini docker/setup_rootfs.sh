#!/bin/bash
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOTFS_DIR="${SCRIPT_DIR}/rootfs"

echo "Setting up minimal rootfs in ${ROOTFS_DIR}..."

# Clean old rootfs
rm -rf "${ROOTFS_DIR}"
mkdir -p "${ROOTFS_DIR}"/{bin,sbin,usr/bin,usr/sbin,proc,sys,dev,tmp,etc}

# Copy busybox binary
BUSYBOX_PATH=$(which busybox || echo "/usr/bin/busybox")
if [ ! -f "$BUSYBOX_PATH" ]; then
    echo "Error: busybox binary not found!"
    exit 1
fi

cp "$BUSYBOX_PATH" "${ROOTFS_DIR}/bin/busybox"
chmod +x "${ROOTFS_DIR}/bin/busybox"

# Create relative symlinks for busybox utilities inside rootfs/bin
cd "${ROOTFS_DIR}/bin"
for applet in $("${ROOTFS_DIR}/bin/busybox" --list); do
    if [ "$applet" != "busybox" ]; then
        ln -sf busybox "$applet"
    fi
done
cd "${SCRIPT_DIR}"

# Basic hostname and passwd files
echo "mini-container" > "${ROOTFS_DIR}/etc/hostname"
echo "root:x:0:0:root:/root:/bin/sh" > "${ROOTFS_DIR}/etc/passwd"

echo "Rootfs successfully set up with relative symlinks at ${ROOTFS_DIR}!"
