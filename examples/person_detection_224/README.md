# Person detection at 224x224

Classifies 20 built-in color photos as "person" or "no person" on a Pico 2 and
prints the results over USB. No camera is needed.

The model is the MobileNetV2 person detector from
[Wake Vision](https://github.com/harvard-edge/Wake_Vision) (Apache-2.0). As
published, it asks TensorFlow Lite Micro for 1,215,024 bytes of RAM, and the
RP2350 has 520 KB. `person_detect_224.tflite` is the same model rewritten by
`tigris export` from [TiGrIS](https://github.com/raws-labs/tigris), which
computes the large layers in row bands. It uses 381,108 bytes of tensor arena,
returns the same outputs and does 8.75% more multiply-accumulates.

## Build

The example runs on TensorFlow Lite Micro from
[pico-tflmicro](https://github.com/raspberrypi/pico-tflmicro), which the build
fetches. The TiGrIS runtime is not involved.

```bash
PICO_SDK_PATH=/path/to/pico-sdk cmake -S . -B build -DPICO_BOARD=pico2_w    # or pico2
cmake --build build
```

Copy the `.uf2` file to the board and open its USB serial port. On a Pico 2 W:

```
Person detection, 224x224 RGB
Tensor arena: 381108 of 393216 bytes used
scaffold         no person  person  21%  wrong  (1726 ms)
builder          person     person  97%  right  (1726 ms)
cyclist          person     person  63%  right  (1726 ms)
...
18 of 20 photos right
```

## Run it without a board

`qemu/` runs three versions of the model in QEMU, on a Cortex-M33 whose linker
script (`mps2_an505.ld`) leaves the firmware 511 KB of RAM. It needs CMake,
`arm-none-eabi-gcc`, `qemu-system-arm` and Python 3; the build fetches the rest.

```bash
cmake -S qemu -B build-qemu && cmake --build build-qemu -j4 --target run
```

```
published
Failed to resize buffer. Requested: 1215024, available 450296, missing: 764728
AllocateTensors() failed

no_padding
Failed to resize buffer. Requested: 841632, available 450680, missing: 390952
AllocateTensors() failed

converted
Tensor arena: 381108 of 503600 bytes used
scaffold         no person  scores 203  53  wrong
builder          person     scores   8 248  right
...
18 of 20 photos right
```

- `published` is the model as Wake Vision publishes it.
- `no_padding` is that model without its four `PAD` layers. The convolution behind
  each of them adds the zeros itself (`fold_padding.py`).
- `converted` is `person_detect_224.tflite`, the output of `tigris export`, which
  also computes the large layers in row bands.

With `-DRAM_KB=2048` on the first command all three run and print the same scores.
QEMU does not model the time a chip needs.

## Convert the model

```bash
pip install tigris-ml
curl -LO https://raw.githubusercontent.com/harvard-edge/Wake_Vision/241fca74e10f5c71a18faed7821d81eb16601654/model_zoo/wv_quality_mobilenetv2.tflite
tigris export wv_quality_mobilenetv2.tflite -o person_detect_224.tflite
```

To see the original model fail, copy `wv_quality_mobilenetv2.tflite` over
`person_detect_224.tflite` and build again:

```
Failed to resize buffer. Requested: 1215024, available 339912, missing: 875112
AllocateTensors() failed
```

## Photos

`photos.yuv` holds the photos, scaled to 224x224. All are from Wikimedia Commons
and released under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
The first ten show people.

| Photo | Author |
|---|---|
| [scaffold](https://commons.wikimedia.org/wiki/File:Construction_workers_in_Iran_01.jpg) | Mostafameraji |
| [builder](https://commons.wikimedia.org/wiki/File:Construction_workers_in_Iran_13.jpg) | Mostafameraji |
| [cyclist](https://commons.wikimedia.org/wiki/File:Man_riding_a_bicycle_in_a_snowstorm_in_Quebec_city,_Quebec,_Canada.jpg) | Wilfredor |
| [skier](https://commons.wikimedia.org/wiki/File:Skier_on_a_slope_%28Unsplash%29.jpg) | Leon Christopher |
| [fisherman](https://commons.wikimedia.org/wiki/File:Fisherman_in_a_Wooden_Boat_on_Calm_Waters.jpg) | Bejov590 |
| [hikers](https://commons.wikimedia.org/wiki/File:Hikers_climbing_Mount_Cameroon_Mountain.jpg) | Ecobrown |
| [fruit seller](https://commons.wikimedia.org/wiki/File:Old_House_fruit_seller_from_Valencia.jpg) | Wilfredor |
| [cook](https://commons.wikimedia.org/wiki/File:Failatu_Abdul_Razak_%28Chef_Faila%29.jpg) | OJjnr |
| [bass player](https://commons.wikimedia.org/wiki/File:Bassplayer_on_stage.jpg) | Levi Damasceno |
| [reader](https://commons.wikimedia.org/wiki/File:Woman_reading_a_book_on_lap_%28Unsplash%29.jpg) | Prasanna Kumar |
| [lighthouse](https://commons.wikimedia.org/wiki/File:Vieste_Lighthouse_01.jpg) | Bernard Gagnon |
| [seats](https://commons.wikimedia.org/wiki/File:Chairs,_blue_bottle,_Generalife,_Granada,_Spain.jpg) | Jebulon |
| [cat](https://commons.wikimedia.org/wiki/File:Young_tabby_cat_keeping_watch.jpg) | W.carter |
| [dog](https://commons.wikimedia.org/wiki/File:Dog_in_Chacachacare.jpg) | Wilfredor |
| [sheep](https://commons.wikimedia.org/wiki/File:Sheep_in_Mongolia_01.jpg) | Bernard Gagnon |
| [pots](https://commons.wikimedia.org/wiki/File:Kitchen_from_Northeast_Brazil.jpg) | Wilfredor |
| [car](https://commons.wikimedia.org/wiki/File:Chevrolet_car_in_Quebec_city.jpg) | Wilfredor |
| [bicycle](https://commons.wikimedia.org/wiki/File:Fixed_bollard_bicycle_stand.jpg) | Jeroen Hoek |
| [pomegranate](https://commons.wikimedia.org/wiki/File:Punica_granatum_fruit_Grenade.jpg) | Jebulon |
| [barn](https://commons.wikimedia.org/wiki/File:G%C3%A5seberg_Sheep_Farm.jpg) | W.carter |
