/* Auto-generated-code API.  This header is target-neutral. */
#ifndef TIGRIS_CODEGEN_CORE_H
#define TIGRIS_CODEGEN_CORE_H

#include <stdint.h>

#include "tigris.h"
#include "tigris_executor.h"
#include "tigris_iface.h"
#include "tigris_loader.h"
#include "tigris_mem.h"

/* Model-specific compile-time requirements for static embedding. The plan
 * cost model uses 32-byte allocations, conservatively covering supported
 * runtimes whose TIGRIS_TENSOR_ALIGN is at most this value. Backend-specific
 * scratch/workspace is prepared separately and is not included here. */
#define TIGRIS_CODEGEN_TENSOR_CAPACITY 375u
#define TIGRIS_CODEGEN_PLAN_TENSOR_ALIGNMENT_BYTES 32u
#if TIGRIS_TENSOR_ALIGN > TIGRIS_CODEGEN_PLAN_TENSOR_ALIGNMENT_BYTES
#error "TIGRIS_TENSOR_ALIGN is above the 32-byte alignment the arena sizes in this header assume; build with -DTIGRIS_TENSOR_ALIGN=32 or lower"
#endif
#define TIGRIS_CODEGEN_PLAN_BUDGET_BYTES 49152u
#define TIGRIS_CODEGEN_WEIGHT_DECOMPRESSION_RESERVE_BYTES 0u
#define TIGRIS_CODEGEN_CORE_FAST_ARENA_BYTES 49152u
/* Slow memory the plan needs; for 0 pass a NULL slow arena of size 0. */
#define TIGRIS_CODEGEN_CORE_SLOW_ARENA_BYTES 286720u
#define TIGRIS_CODEGEN_EXECUTOR_WORKSPACE_BYTES \
    TIGRIS_EXECUTOR_WORKSPACE_BYTES_FOR_LIMITS(375u, 4u, 4u, 4u, 4u, 0u)
/* Variables the model keeps across runs; 0 when it keeps none. A plan with
 * state runs through tigris_codegen_run_with_state on a buffer of this size,
 * prepared once with tigris_state_init(), which also resets it. */
#define TIGRIS_CODEGEN_STATE_BYTES 0u

typedef void (*tigris_codegen_input_init_fn)(
    void *data, uint32_t size_bytes, uint16_t tensor_index, void *user_ctx);

/* Load and validate the serialized plan supplied by the embedding app. */
tigris_error_t tigris_codegen_load_plan(
    const uint8_t *plan_data, uint32_t plan_len, tigris_plan_t *out_plan);

/* Set up runtime memory, prepare the selected backend, and place inputs with
 * tigris_input_alloc(). Call once before using reset/run. ``init_input`` may
 * be NULL. Returns TIGRIS_ERR_TENSOR_SLOTS when tensor_capacity is below the
 * plan's tensor count, and TIGRIS_ERR_MEM when an arena is too small. */
tigris_error_t tigris_codegen_init(
    const tigris_plan_t *plan, tigris_mem_t *mem,
    void **tensor_ptrs, uint16_t tensor_capacity,
    void *fast_arena, uint32_t fast_arena_size,
    void *slow_arena, uint32_t slow_arena_size,
    tigris_codegen_input_init_fn init_input, void *user_ctx);

/* Reset activations and inputs for another inference. The backend reservation
 * created by init is retained, so CMSIS-NN scratch cannot alias activations.
 * Read the outputs first: reset drops every tensor, and a plan that reads
 * its inputs in place leaves its outputs in the fast arena, where the next
 * inputs go. */
tigris_error_t tigris_codegen_reset(
    const tigris_plan_t *plan, tigris_mem_t *mem,
    tigris_codegen_input_init_fn init_input, void *user_ctx);

/* The backend dispatcher is generated from --backend. */
tigris_kernel_fn tigris_codegen_dispatch(void);

/* Run using the generated dispatcher and caller-owned executor workspace. */
tigris_exec_error_t tigris_codegen_run(
    const tigris_plan_t *plan, tigris_mem_t *mem, tigris_exec_stats_t *stats,
    tigris_executor_workspace_t *workspace);

/* Plan-sized alternative: no generic executor limits are reserved. */
tigris_exec_error_t tigris_codegen_run_with_workspace_buffer(
    const tigris_plan_t *plan, tigris_mem_t *mem, tigris_exec_stats_t *stats,
    void *workspace, size_t workspace_size);

/* Plan-sized run that reads and updates the state buffer; required for a
 * plan with state, valid for any plan. */
tigris_exec_error_t tigris_codegen_run_with_state(
    const tigris_plan_t *plan, tigris_mem_t *mem, tigris_exec_stats_t *stats,
    void *workspace, size_t workspace_size, void *state, size_t state_size);

#endif
