/* Operator kernels this plan uses. Build the TiGrIS runtime with
 * TIGRIS_OP_CONFIG set to this file (the CMake cache variable of that name, or
 * -DTIGRIS_OP_CONFIG='"path"') so it links only these; a plan that needs any
 * other kernel then fails to load. */
#ifndef MODEL_KERNELS_H
#define MODEL_KERNELS_H

#define TIGRIS_KERNEL_DEFAULT 0
#define TIGRIS_KERNEL_S8_ADD 1
#define TIGRIS_KERNEL_S8_CONCAT 1
#define TIGRIS_KERNEL_S8_CONV 1
#define TIGRIS_KERNEL_S8_DEPTHWISE 1
#define TIGRIS_KERNEL_S8_MAX_POOL 1
#define TIGRIS_KERNEL_S8_MUL 1
#define TIGRIS_KERNEL_S8_RESHAPE 1
#define TIGRIS_KERNEL_S8_RESIZE 1
#define TIGRIS_KERNEL_S8_SIGMOID 1
#define TIGRIS_KERNEL_S8_TRANSPOSE 1

#endif
