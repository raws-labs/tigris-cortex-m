/* Operator kernels this plan uses. Build the TiGrIS runtime with
 * TIGRIS_OP_CONFIG set to this file (the CMake cache variable of that name, or
 * -DTIGRIS_OP_CONFIG='"path"') so it links only these; a plan that needs any
 * other kernel then fails to load. */
#ifndef TIGRIS_CODEGEN_CORE_KERNELS_H
#define TIGRIS_CODEGEN_CORE_KERNELS_H

#define TIGRIS_KERNEL_DEFAULT 0
#define TIGRIS_KERNEL_S8_CONV 1
#define TIGRIS_KERNEL_S8_DEPTHWISE 1
#define TIGRIS_KERNEL_S8_FLATTEN 1
#define TIGRIS_KERNEL_S8_FULLY_CONN 1
#define TIGRIS_KERNEL_S8_GLOBAL_AVG 1

#endif
