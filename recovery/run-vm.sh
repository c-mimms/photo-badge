#!/bin/sh
# Boots an Alpine VM that takes over the badge's USB device. macOS needs sudo for this.
# usage: sudo sh recovery/run-vm.sh DIR    DIR holds alpine.iso, vars.fd (64 MB, empty) and work.qcow2
VM=$1
exec /opt/homebrew/bin/qemu-system-aarch64 -M virt -accel hvf -cpu host -m 8192 -smp 8 \
  -drive if=pflash,format=raw,file=/opt/homebrew/share/qemu/edk2-aarch64-code.fd,readonly=on \
  -drive if=pflash,format=raw,file="$VM/vars.fd" \
  -cdrom "$VM/alpine.iso" \
  -drive if=virtio,format=qcow2,file="$VM/work.qcow2" \
  -netdev user,id=n0 -device virtio-net-pci,netdev=n0 \
  -device qemu-xhci -device usb-host,vendorid=0x4c4a,productid=0x4155 -device usb-host,vendorid=0x4c4a,productid=0x3442 \
  -nographic
