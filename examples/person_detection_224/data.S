#ifndef MODEL
#define MODEL "person_detect_224.tflite"
#endif
.section .rodata
.balign 16
.global g_model
g_model:
.incbin MODEL
.global g_photos
g_photos:
.incbin "photos.yuv"
