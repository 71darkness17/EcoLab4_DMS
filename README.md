# EcoLab4: DMS task scheduler for Eco OS

## Description

This project demonstrates a preemptive, timer-driven task scheduler for Eco OS using Deadline Monotonic Scheduling (DMS). Tasks with shorter relative deadlines receive higher fixed priority; the demo runs three periodic tasks to illustrate scheduling and preemption.

## Deploy

1. Install Qemu
2. Run `<path_to_repo>/MySimpleEcoOS/AssemblyFiles/EcoOS/aarch64_gcc_13_2_1/run.sh`. It uses prebuilded kernel8.img to run EcoOS on Qemu Emulator.
    - If host platform is not Linux - edit `-display gtk` in `run.sh` with correct display tool of your system.

## Demonstration

1. Task 1 runs first, because it has lowest deadline
2. Task 2 runs after it
3. When Task 1 is ready for another run it interrupts Task 2
4. After Task 1 is finished Task 2 continue working
5. After Task 2 is finished Task 3 runs
6. Task 1 interrupts Task 3

![demo image](demo.png)