// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
// The headers come from picolibc, and Clang has the settings of a Cortex-M4
// with FPU.
#include <stdio.h>
#ifndef __PICOLIBC__
#error "this is not the stdio.h of picolibc"
#endif
#ifndef __ARM_ARCH_7EM__
#error "this is not a Cortex-M4"
#endif
#ifndef __ARM_PCS_VFP
#error "the calling convention does not use the FPU registers"
#endif
#if __ARM_FP != 6
#error "this is not the FPU of a Cortex-M4"
#endif
