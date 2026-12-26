    .section .rodata
    .balign 16
    .global g_plan
g_plan: .incbin "yolox_nano_256.tgrs"
    .global g_plan_end
g_plan_end:
    .global g_photos
g_photos: .incbin "photos.rgb"
