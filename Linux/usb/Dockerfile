# Tools for building the bootable USB image (mkosi) and test-booting it (QEMU with UEFI and
# Secure Boot). From the repository root:
#   docker build -t hachi-usb-builder Linux/usb
# Linux/usb/build.sh uses it.
FROM debian:trixie

RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        mkosi systemd-repart systemd-container apt debian-archive-keyring bubblewrap \
        grub-common grub2-common grub-pc-bin grub-efi-amd64-bin \
        dosfstools mtools erofs-utils e2fsprogs exfatprogs util-linux fdisk cpio zstd xz-utils kmod \
        qemu-system-x86 qemu-utils ovmf netpbm netcat-openbsd \
    && rm -rf /var/lib/apt/lists/*
