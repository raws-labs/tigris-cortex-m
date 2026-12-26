/* Written by convert.py. */
#pragma once
#include <stdint.h>

#define SIDE 256
#define LABEL_COUNT 80
#define PHOTO_COUNT 6

extern const uint8_t g_plan[], g_plan_end[];
extern const uint8_t g_photos[PHOTO_COUNT][SIDE * SIDE * 3];

static const char *const photo_names[] = {"bicycle", "boat", "cat", "cyclist", "fruit seller", "reader"};
static const uint32_t expected_crc[] = {0x7920c63bu, 0x2fee92f4u, 0xf900659au, 0x24387287u, 0x9bb5a285u, 0x4d0f5729u};
static const char *const labels[] = {
    "person", "bicycle", "car", "motorcycle", "airplane", "bus", "train", "truck",
    "boat", "traffic light", "fire hydrant", "stop sign", "parking meter", "bench", "bird", "cat",
    "dog", "horse", "sheep", "cow", "elephant", "bear", "zebra", "giraffe",
    "backpack", "umbrella", "handbag", "tie", "suitcase", "frisbee", "skis", "snowboard",
    "sports ball", "kite", "baseball bat", "baseball glove", "skateboard", "surfboard", "tennis racket", "bottle",
    "wine glass", "cup", "fork", "knife", "spoon", "bowl", "banana", "apple",
    "sandwich", "orange", "broccoli", "carrot", "hot dog", "pizza", "donut", "cake",
    "chair", "couch", "potted plant", "bed", "dining table", "toilet", "tv", "laptop",
    "mouse", "remote", "keyboard", "cell phone", "microwave", "oven", "toaster", "sink",
    "refrigerator", "book", "clock", "vase", "scissors", "teddy bear", "hair drier", "toothbrush"};
