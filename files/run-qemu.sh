#!/bin/bash
# Boot the QNX 8.0 Quick Start image for QEMU (x86_64) on an Apple Silicon Mac, headless.
# SSH to the guest on localhost:2222. -snapshot: the disk image is never modified.
IMG=${IMG:-$HOME/qnx800/images/qemu/qemu/output}
exec qemu-system-x86_64 -snapshot \
  -cpu max -smp 4 -m 4G -accel tcg,thread=multi \
  -kernel "$IMG/ifs.bin" \
  -drive file="$IMG/disk-qemu.vmdk",if=ide \
  -netdev user,id=net0,hostfwd=tcp:127.0.0.1:2222-:22 -device virtio-net-pci,netdev=net0 \
  -object rng-random,filename=/dev/urandom,id=rng0 -device virtio-rng-pci,rng=rng0 \
  -display none -vga none -serial mon:stdio
