# YOLOX-Nano object detection at 256x256

Finds objects of the 80 COCO classes in six built-in photos on a Raspberry Pi Pico 2 and prints the
boxes over USB. No camera is needed. Measured on a Pico 2 W at 150 MHz, on one Cortex-M33 core:

| | |
|---|---|
| Time per photo | 5.62 s |
| RAM for the model | 328 KiB of arenas and 6.4 KiB of bookkeeping, of 520 KiB |
| Model in flash | 1018 KiB |
| COCO val2017 mAP50-95 | 16.9 as int8 with TiGrIS, 17.1 with ONNX Runtime, 19.5 as float; computed on a PC |

[TiGrIS](https://github.com/raws-labs/tigris) compiles the model into a plan that computes the large
layers in row bands. Without the bands it needs 768 KiB, more than the chip has.

## Build

The build fetches the TiGrIS runtime and CMSIS-NN.

```bash
PICO_SDK_PATH=/path/to/pico-sdk cmake -S . -B build -DPICO_BOARD=pico2_w    # or pico2
cmake --build build
```

Copy the `.uf2` file to the board and open its USB serial port:

```
bicycle: 5.62 s, same bytes as tigris run on a PC
  bicycle    0.90  box 0 4 256 234
boat: 5.62 s, same bytes as tigris run on a PC
  boat       0.58  box 69 52 182 230
  person     0.55  box 92 47 117 88
```

Each line below a photo is one object: class, score, and the left, top, right and bottom edge in
pixels.

## Convert the model

The model is [YOLOX-Nano](https://github.com/Megvii-BaseDetection/YOLOX) by Megvii (Apache-2.0),
trained on COCO. `convert.py` sets its input to 256x256, merges the slices at its start into the first
convolution, rescales channels of very different size so that int8 can hold them, and quantizes it:

```bash
pip install tigris-ml==0.16.2 onnx==1.24.0 onnxruntime==1.32.0 pillow
python convert.py /path/to/calibration/images
```

The files here were calibrated on 64 images of COCO train2017. For your own photos, replace the ones in
`photos/` and run `convert.py` again.

## Photos

All are from Wikimedia Commons, released under
[CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/), cropped and scaled to 256x256.

| Photo | Author |
|---|---|
| [bicycle](https://commons.wikimedia.org/wiki/File:Fixed_bollard_bicycle_stand.jpg) | Jeroen Hoek |
| [boat](https://commons.wikimedia.org/wiki/File:Fisherman_in_a_Wooden_Boat_on_Calm_Waters.jpg) | Bejov590 |
| [cat](https://commons.wikimedia.org/wiki/File:Young_tabby_cat_keeping_watch.jpg) | W.carter |
| [cyclist](https://commons.wikimedia.org/wiki/File:Man_riding_a_bicycle_in_a_snowstorm_in_Quebec_city,_Quebec,_Canada.jpg) | Wilfredor |
| [fruit seller](https://commons.wikimedia.org/wiki/File:Old_House_fruit_seller_from_Valencia.jpg) | Wilfredor |
| [reader](https://commons.wikimedia.org/wiki/File:Woman_reading_a_book_on_lap_%28Unsplash%29.jpg) | Prasanna Kumar |
