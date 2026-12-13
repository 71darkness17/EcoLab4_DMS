# EcoLab4: DMS task scheduler for Eco OS

## Description

This project demonstrates a preemptive, timer-driven task scheduler for Eco OS using Deadline Monotonic Scheduling (DMS). Tasks with shorter relative deadlines receive higher fixed priority; the demo runs three periodic tasks to illustrate scheduling and preemption.

## Deploy

1. Install Qemu
2. Run `<path_to_repo>/MySimpleEcoOS/AssemblyFiles/EcoOS/aarch64_gcc_13_2_1/run.sh`. It uses prebuilded kernel8.img to run EcoOS on Qemu Emulator.
    - If host platform is not Linux - edit `-display gtk` in `run.sh` with correct display tool of your system.
