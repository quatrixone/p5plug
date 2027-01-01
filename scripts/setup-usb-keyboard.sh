#!/usr/bin/env bash
# Create a dedicated USB boot keyboard on a host with an existing gadget-mode UDC.
set -euo pipefail
[[ $EUID -eq 0 ]] || { echo "Run as root." >&2; exit 1; }
gid="${1:?Usage: setup-usb-keyboard.sh NUMERIC_HID_GROUP_ID}"
[[ $gid =~ ^[0-9]+$ ]] || exit 1
modprobe libcomposite
root=/sys/kernel/config/usb_gadget
[[ -d $root ]] || { echo "Mount configfs and enable USB gadget mode first." >&2; exit 1; }
shopt -s nullglob
udcs=(/sys/class/udc/*)
[[ ${#udcs[@]} -eq 1 ]] || { echo "Expected exactly one USB device controller." >&2; exit 1; }
# Never unbind or replace a gadget that is already using this USB port.
for g in "$root"/*; do
    [[ -d $g ]] || continue
    [[ -z $(cat "$g/UDC") ]] || { echo "Another USB gadget is already bound." >&2; exit 1; }
done
existing=(/dev/hidg*)
[[ ${#existing[@]} -eq 0 ]] || { echo "Existing HID gadget device; refusing to change it." >&2; exit 1; }
g="$root/p5plug-keyboard"
[[ ! -e $g ]] || { echo "Existing p5plug gadget; remove it explicitly before reconfiguring." >&2; exit 1; }
mkdir "$g"
# Development vendor/product IDs; assign appropriate IDs for distributed hardware.
echo 0x1d6b > "$g/idVendor"
echo 0x0104 > "$g/idProduct"
echo 0x0200 > "$g/bcdUSB"
mkdir "$g/strings/0x409"
echo p5plug > "$g/strings/0x409/manufacturer"
echo 'p5plug recovery keyboard' > "$g/strings/0x409/product"
mkdir "$g/configs/c.1"
# The hub is independently powered. This descriptor does not provide electrical isolation.
echo 0xC0 > "$g/configs/c.1/bmAttributes"
echo 0 > "$g/configs/c.1/MaxPower"
mkdir "$g/functions/hid.usb0"
echo 1 > "$g/functions/hid.usb0/protocol"
echo 1 > "$g/functions/hid.usb0/subclass"
echo 8 > "$g/functions/hid.usb0/report_length"
# Standard keyboard input report: modifiers, reserved byte, six key usage IDs.
printf '\x05\x01\x09\x06\xa1\x01\x05\x07\x19\xe0\x29\xe7\x15\x00\x25\x01\x75\x01\x95\x08\x81\x02\x95\x01\x75\x08\x81\x01\x95\x06\x75\x08\x15\x00\x25\x65\x05\x07\x19\x00\x29\x65\x81\x00\xc0' > "$g/functions/hid.usb0/report_desc"
ln -s "$g/functions/hid.usb0" "$g/configs/c.1/hid.usb0"
echo "${udcs[0]##*/}" > "$g/UDC"
for _ in {1..20}; do [[ -c /dev/hidg0 ]] && break; sleep .1; done
[[ -c /dev/hidg0 ]] || { echo "HID device not found." >&2; exit 1; }
chgrp "$gid" /dev/hidg0
chmod 0660 /dev/hidg0
echo "USB keyboard configured at /dev/hidg0."
