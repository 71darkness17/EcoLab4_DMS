#!/bin/bash
qemu-system-aarch64 \
  -M raspi3b \
  -kernel kernel8.img \
  -serial stdio \
  -d guest_errors,unimp -D qemu.log \
  -trace enable=2835_mbox* \
  -display gtk 
