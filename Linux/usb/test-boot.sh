#!/bin/sh
# Boots a Hachi Studio USB image in QEMU as a PC would: UEFI with Secure Boot on and Microsoft's
# keys enrolled, the image on a 16 GB USB stick. Saves screenshots into build-usb/boot-*.png.
# Run from the repository root:
#   Linux/usb/test-boot.sh build-usb/hachi-studio-usb.img [seconds]
#
# CLICKS="x,y key:ret ..." clicks those screen points or presses those keys (QEMU sendkey names) once the app is up (from CLICK_AFTER seconds,
# 150 by default), one every 20 seconds, with a screenshot after each: boot-click-N.png.
#
# The stick is a copy, kept as build-usb/test-stick.img, so a second run boots it again with
# its songs partition already made (BOOT_AGAIN=1 keeps the copy instead of starting afresh).
set -eu

IMAGE=$1
SECONDS_TO_RUN=${2:-420}
OUT=$(dirname "$IMAGE")

docker run --rm -v "$PWD":/src -w /src -e IMAGE="$IMAGE" -e OUT="$OUT" -e RUN="$SECONDS_TO_RUN" \
    -e BOOT_AGAIN="${BOOT_AGAIN:-0}" -e CLICKS="${CLICKS:-}" -e CLICK_AFTER="${CLICK_AFTER:-150}" $( [ -e /dev/kvm ] && echo --device /dev/kvm ) \
    hachi-usb-builder sh -euc '
        stick=$OUT/test-stick.img
        if [ "$BOOT_AGAIN" != 1 ] || [ ! -e "$stick" ]; then
            cp "$IMAGE" "$stick"
            truncate -s 16G "$stick"
        fi
        cp /usr/share/OVMF/OVMF_VARS_4M.ms.fd /tmp/vars.fd
        accel=tcg; [ -e /dev/kvm ] && accel=kvm
        qemu-system-x86_64 -machine q35,smm=on,accel=$accel -m 3G -smp 4 \
            -global driver=cfi.pflash01,property=secure,value=on \
            -drive if=pflash,format=raw,unit=0,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.secboot.fd \
            -drive if=pflash,format=raw,unit=1,file=/tmp/vars.fd \
            -device qemu-xhci -drive if=none,id=stick,format=raw,file="$stick" \
            -device usb-storage,drive=stick,removable=on -device usb-tablet \
            -vga std -display none -serial file:"$OUT/boot-serial.log" \
            -monitor unix:/tmp/mon,server,nowait -qmp unix:/tmp/qmp,server,nowait &
        qemu=$!
        shot() { echo "screendump /tmp/s.ppm" | nc -U -q1 /tmp/mon >/dev/null 2>&1 || true; sleep 2
                 pnmtopng /tmp/s.ppm > "$OUT/boot-$1.png" 2>/dev/null && echo "screenshot boot-$1.png"; }
        mon() { echo "$1" | nc -U -q1 /tmp/mon >/dev/null 2>&1 || true; }
        # A click at screen pixel x,y: the tablet takes positions scaled to 0-32767 of the screen.
        qmp() { printf "%s\n" "{\"execute\":\"qmp_capabilities\"}" "$1" | nc -U -q1 /tmp/qmp >/dev/null 2>&1 || true; }
        click() {
            size=$(sed -n 2p /tmp/s.ppm); w=${size% *}; h=${size#* }
            x=$(($1 * 32767 / w)); y=$(($2 * 32767 / h))
            qmp "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":[{\"type\":\"abs\",\"data\":{\"axis\":\"x\",\"value\":$x}},{\"type\":\"abs\",\"data\":{\"axis\":\"y\",\"value\":$y}}]}}"
            sleep 0.5
            for down in true false; do
                qmp "{\"execute\":\"input-send-event\",\"arguments\":{\"events\":[{\"type\":\"btn\",\"data\":{\"down\":$down,\"button\":\"left\"}}]}}"
                sleep 0.2
            done
        }
        t=0
        if [ -n "$CLICKS" ]; then
            while [ $t -lt "$CLICK_AFTER" ]; do sleep 30; t=$((t + 30)); shot $(printf %03d $t); done
            n=0
            for point in $CLICKS; do
                n=$((n + 1))
                case $point in key:*) mon "sendkey ${point#key:}" ;; *) click ${point%,*} ${point#*,} ;; esac
                sleep 18; t=$((t + 20)); shot click-$n
            done
        fi
        while [ $t -lt "$RUN" ] && kill -0 $qemu 2>/dev/null; do
            sleep 30; t=$((t + 30)); shot $(printf %03d $t)
        done
        if kill -0 $qemu 2>/dev/null; then echo "quit" | nc -U -q1 /tmp/mon >/dev/null 2>&1 || true
        else echo "the machine powered itself off after about $t seconds"; fi
        wait $qemu || true
        echo "--- the stick afterwards:"; sfdisk -l "$stick" | sed -n "/^Device/,\$p"
    '
