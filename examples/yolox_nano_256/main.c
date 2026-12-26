/* YOLOX-Nano object detection on a Raspberry Pi Pico 2. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "data.h"
#include "model.h"
#include "pico/stdlib.h"
#include "tigris_kernels_cmsis_nn.h"

#define SCORE_MIN 0.3f
#define OVERLAP_MAX 0.45f
#define BOXES_MAX 64

static uint8_t fast[TIGRIS_CODEGEN_CORE_FAST_ARENA_BYTES] __attribute__((aligned(32)));
static uint8_t slow[TIGRIS_CODEGEN_CORE_SLOW_ARENA_BYTES] __attribute__((aligned(32)));
static uint8_t workspace[TIGRIS_CODEGEN_EXECUTOR_WORKSPACE_BYTES] __attribute__((aligned(8)));
static void *tensors[TIGRIS_CODEGEN_TENSOR_CAPACITY];

typedef struct { float x0, y0, x1, y1, score; int label; } box_t;

/* Prepares the arenas for one run and copies the photo in: BGR rows, each byte minus 128.
 * Both arenas are in the same RAM, so CMSIS-NN may take its scratch from the slow one. */
static bool load_photo(const tigris_plan_t *plan, tigris_mem_t *mem, const uint8_t *photo)
{
    uint16_t input = plan->model_inputs[0];
    tigris_cmsis_nn_deinit(mem);
    memset(tensors, 0, sizeof tensors);
    if (tigris_mem_init(mem, tensors, plan->header->num_tensors, fast, sizeof fast, slow, sizeof slow) !=
            TIGRIS_MEM_OK ||
        tigris_cmsis_nn_prepare_with_slow(plan, mem) != 0 || tigris_input_alloc(plan, mem, input) != TIGRIS_OK)
        return false;
    int8_t *pixels = mem->tensor_ptrs[input];
    for (uint32_t i = 0; i < plan->tensors[input].size_bytes; i += 3)
        for (int c = 0; c < 3; c++) pixels[i + c] = (int8_t)(photo[i + 2 - c] - 128);
    return true;
}

static uint32_t crc32(const uint8_t *data, uint32_t size)
{
    uint32_t crc = ~0u;
    while (size--) {
        crc ^= *data++;
        for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xEDB88320u & -(crc & 1u));
    }
    return ~crc;
}

static float overlap(const box_t *a, const box_t *b)
{
    float w = MIN(a->x1, b->x1) - MAX(a->x0, b->x0);
    float h = MIN(a->y1, b->y1) - MAX(a->y0, b->y0);
    if (w <= 0 || h <= 0) return 0;
    float both = w * h;
    return both / ((a->x1 - a->x0) * (a->y1 - a->y0) + (b->x1 - b->x0) * (b->y1 - b->y0) - both);
}

/* The output has one row per cell of a 32x32, a 16x16 and an 8x8 grid: the box center as an offset
 * from the cell, the log of its size in cells, the score that there is an object, and one score per
 * class. Returns the boxes, best first; of overlapping boxes of one class only the best stays. */
static int find_boxes(const int8_t *out, float scale, int zero, box_t *boxes)
{
    int count = 0;
    for (int cell = 8; cell <= 32; cell *= 2)
        for (int gy = 0; gy < SIDE / cell; gy++)
            for (int gx = 0; gx < SIDE / cell; gx++, out += 5 + LABEL_COUNT) {
                const int8_t *classes = out + 5;
                int label = 0;
                for (int c = 1; c < LABEL_COUNT; c++) if (classes[c] > classes[label]) label = c;
                float score = (out[4] - zero) * scale * (classes[label] - zero) * scale;
                if (score < SCORE_MIN) continue;
                float x = ((out[0] - zero) * scale + gx) * cell, y = ((out[1] - zero) * scale + gy) * cell;
                float w = expf((out[2] - zero) * scale) * cell, h = expf((out[3] - zero) * scale) * cell;
                box_t box = {x - w / 2, y - h / 2, x + w / 2, y + h / 2, score, label};
                if (count == BOXES_MAX && boxes[count - 1].score >= score) continue;
                int at = count < BOXES_MAX ? count++ : BOXES_MAX - 1;
                for (; at > 0 && boxes[at - 1].score < score; at--) boxes[at] = boxes[at - 1];
                boxes[at] = box;
            }
    int kept = 0;
    for (int i = 0; i < count; i++) {
        bool keep = true;
        for (int k = 0; k < kept; k++)
            if (boxes[k].label == boxes[i].label && overlap(&boxes[k], &boxes[i]) > OVERLAP_MAX) keep = false;
        if (keep) boxes[kept++] = boxes[i];
    }
    return kept;
}

static int pixel(float v) { return v < 0 ? 0 : v > SIDE ? SIDE : (int)(v + 0.5f); }

static void stop(const char *step, const char *reason)
{
    printf("%s: %s\n", step, reason);
    for (;;) tight_loop_contents();
}

int main(void)
{
    stdio_init_all();
    while (!stdio_usb_connected()) sleep_ms(10);
    sleep_ms(200);
    printf("\nYOLOX-Nano int8, %dx%d, on a Raspberry Pi Pico 2 with TiGrIS %s\n", SIDE, SIDE, TIGRIS_RELEASE);

    tigris_plan_t plan;
    static tigris_mem_t mem;
    tigris_error_t error = tigris_plan_load(g_plan, (uint32_t)(g_plan_end - g_plan), &plan);
    if (error != TIGRIS_OK) stop("load", tigris_error_str(error));
    printf("RAM: %u bytes of arenas (%u + %u), %u bytes of bookkeeping\n\n", (unsigned)(sizeof fast + sizeof slow),
           (unsigned)sizeof fast, (unsigned)sizeof slow, (unsigned)(sizeof workspace + sizeof tensors));

    for (int n = 0;; n = (n + 1) % PHOTO_COUNT) {
        if (!load_photo(&plan, &mem, g_photos[n])) stop("init", "arenas too small");
        tigris_exec_stats_t stats;
        absolute_time_t start = get_absolute_time();
        tigris_exec_error_t ran = tigris_run_with_workspace_buffer(
            &plan, &mem, tigris_dispatch_kernel_cmsis_nn, NULL, &stats, workspace, sizeof workspace);
        int64_t us = absolute_time_diff_us(start, get_absolute_time());
        if (ran != TIGRIS_EXEC_OK) stop("run", tigris_exec_error_str(ran));

        uint16_t index = plan.model_outputs[0];
        const tigris_tensor_t *tensor = &plan.tensors[index];
        const tigris_quant_param_t *quant = tigris_tensor_quant(&plan, tensor);
        box_t boxes[BOXES_MAX];
        int count = find_boxes(mem.tensor_ptrs[index], quant->scale, (int)quant->zero_point, boxes);
        bool same = crc32(mem.tensor_ptrs[index], tensor->size_bytes) == expected_crc[n];
        printf("%s: %.2f s, %s\n", photo_names[n], us / 1e6,
               same ? "same bytes as tigris run on a PC" : "DIFFERS from tigris run on a PC");
        for (int i = 0; i < count; i++)
            printf("  %-10s %.2f  box %d %d %d %d\n", labels[boxes[i].label], boxes[i].score,
                   pixel(boxes[i].x0), pixel(boxes[i].y0), pixel(boxes[i].x1), pixel(boxes[i].y1));
        if (count == 0) printf("  nothing found\n");
        if (n == PHOTO_COUNT - 1) printf("DONE\n\n");
    }
}
