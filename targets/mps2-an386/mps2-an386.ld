/*
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 *
 * Linker script for the QEMU board mps2-an386 (Arm MPS2 with the AN386
 * image: Cortex-M4 with FPU).
 *
 * QEMU puts the code memory (ZBT SSRAM1, 4 MiB) at address 0 and the data
 * memory (ZBT SSRAM2 and SSRAM3, 4 MiB) at 0x20000000. The Cortex-M4 reads
 * the first stack pointer and the reset address from address 0, so the
 * vector table of the picolibc start-up file must be at the start of the
 * code memory. picolibc.ld puts it there.
 *
 * picolibc.ld (from the picolibc install) holds the sections. This file
 * gives only the memory map.
 */

__flash = 0x00000000;
__flash_size = 4M;
__ram = 0x20000000;
__ram_size = 4M;
__stack_size = 16K;

INCLUDE picolibc.ld
