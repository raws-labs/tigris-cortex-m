"""Convert YOLOX-Nano for the Pico 2: python convert.py CALIBRATION_IMAGES

Writes yolox_nano_256.tgrs, model.h, model_kernels.h, photos.rgb and data.h. CALIBRATION_IMAGES is a
directory of JPEGs like those the model will see; needs tigris-ml==0.17.0, onnx, onnxruntime and pillow.
"""

import shutil
import subprocess
import sys
import tempfile
import urllib.request
import zlib
from pathlib import Path

import numpy as np
import onnx
import onnxruntime as ort
from onnx import TensorProto, helper, numpy_helper, version_converter
from onnxruntime.quantization import CalibrationDataReader, QuantFormat, QuantType, quantize_static
from PIL import Image

SOURCE = "https://github.com/Megvii-BaseDetection/YOLOX/releases/download/0.1.1rc0/yolox_nano.onnx"
SIDE = 256
HERE = Path(__file__).parent
LABELS = """person,bicycle,car,motorcycle,airplane,bus,train,truck,boat,traffic light,fire hydrant,stop sign,
parking meter,bench,bird,cat,dog,horse,sheep,cow,elephant,bear,zebra,giraffe,backpack,umbrella,handbag,tie,
suitcase,frisbee,skis,snowboard,sports ball,kite,baseball bat,baseball glove,skateboard,surfboard,tennis racket,
bottle,wine glass,cup,fork,knife,spoon,bowl,banana,apple,sandwich,orange,broccoli,carrot,hot dog,pizza,donut,cake,
chair,couch,potted plant,bed,dining table,toilet,tv,laptop,mouse,remote,keyboard,cell phone,microwave,oven,toaster,
sink,refrigerator,book,clock,vase,scissors,teddy bear,hair drier,toothbrush""".replace("\n", "").split(",")


def square(path):
    """The image as SIDE x SIDE x 3 RGB bytes, scaled to fit and padded with gray."""
    image = Image.open(path).convert("RGB")
    ratio = min(SIDE / image.width, SIDE / image.height)
    out = np.full((SIDE, SIDE, 3), 114, np.uint8)
    small = np.asarray(image.resize((int(image.width * ratio), int(image.height * ratio)), Image.BILINEAR))
    out[:small.shape[0], :small.shape[1]] = small
    return out


def merge_stem(graph, weights):
    """The model starts with four slices, a Concat and a 3x3 Conv: the same as one 6x6 Conv of stride 2."""
    concat = next(n for n in graph.node if n.op_type == "Concat")
    conv = next(n for n in graph.node if concat.output[0] in n.input)
    old = numpy_helper.to_array(weights[conv.input[1]])
    kernel = np.zeros((old.shape[0], 3, 6, 6), np.float32)
    for part, (row, column) in enumerate([(0, 0), (1, 0), (0, 1), (1, 1)]):
        kernel[:, :, row::2, column::2] = old[:, 3 * part:3 * part + 3]
    graph.initializer.append(numpy_helper.from_array(kernel, "stem"))
    stem = helper.make_node("Conv", ["images", "stem", conv.input[2]], conv.output, name="stem",
                            kernel_shape=[6, 6], strides=[2, 2], pads=[2, 2, 2, 2])
    nodes = [stem if n is conv else n for n in graph.node if n.op_type != "Slice" and n is not concat]
    del graph.node[:]
    graph.node.extend(nodes)


def balance(model, images, limit=20.0):
    """Channels of very different size share one int8 scale, which leaves the small ones almost no
    steps. Where a Conv output exceeds `limit`, divide each channel by its largest value r and
    multiply by r in the next Conv. The activation x * sigmoid(x) between them becomes
    x/r * sigmoid(r * x/r). Returns the int8 ranges to use for the new tensors."""
    graph = model.graph
    weights = {i.name: i for i in graph.initializer}
    source = {o: n for n in graph.node for o in n.output}
    readers = {}
    for node in graph.node:
        for name in node.input:
            readers.setdefault(name, []).append(node)
    found = []
    for sigmoid in (n for n in graph.node if n.op_type == "Sigmoid"):
        x = sigmoid.input[0]
        mul = next((n for n in readers[x] if n.op_type == "Mul"), None)
        after = readers.get(mul.output[0], []) if mul else []
        if after and all(n.op_type == "Conv" for n in after):
            found.append((x, sigmoid, after))
    probe = onnx.ModelProto()
    probe.CopyFrom(model)
    probe.graph.output.extend(helper.make_tensor_value_info(x, TensorProto.FLOAT, None) for x, _, _ in found)
    session = ort.InferenceSession(probe.SerializeToString())
    seen = [[(v.min((0, 2, 3)), v.max((0, 2, 3))) for v in session.run(None, {"images": i})[1:]] for i in images]

    def scale(name, factor):
        value = numpy_helper.to_array(weights[name]) * factor
        weights[name].CopyFrom(numpy_helper.from_array(value.astype(np.float32), name))

    ranges = {}
    for k, (x, sigmoid, after) in enumerate(found):
        low, high = np.min([s[k][0] for s in seen], 0), np.max([s[k][1] for s in seen], 0)
        if max(high.max(), -low.min()) <= limit:
            continue
        r = np.maximum(high, 3.0)
        scale(source[x].input[1], 1 / r[:, None, None, None])
        scale(source[x].input[2], 1 / r)
        for conv in after:
            depthwise = any(a.name == "group" and a.i > 1 for a in conv.attribute)
            scale(conv.input[1], r[:, None, None, None] if depthwise else r[None, :, None, None])
        graph.initializer.append(numpy_helper.from_array(r.astype(np.float32).reshape(-1, 1, 1, 1), x + "_r"))
        back = helper.make_node("Conv", [x, x + "_r"], [x + "_full"], name=x + "_full", kernel_shape=[1, 1],
                                group=len(r))
        graph.node.insert(list(graph.node).index(sigmoid), back)
        sigmoid.input[0] = x + "_full"
        ranges[x] = max((low / r).min(), -2.0), 1.0
        ranges[x + "_full"] = -8.0, 8.0  # sigmoid is flat beyond
    return ranges


class Reader(CalibrationDataReader):
    def __init__(self, images):
        self.images = iter(images)

    def get_next(self):
        image = next(self.images, None)
        return None if image is None else {"images": image}


def main():
    photos = [square(p) for p in sorted(Path(sys.argv[1]).glob("*.jpg"))]
    images = [p[:, :, ::-1].astype(np.float32).transpose(2, 0, 1)[None] for p in photos]
    model = version_converter.convert_version(onnx.load_from_string(urllib.request.urlopen(SOURCE).read()), 13)
    graph = model.graph
    merge_stem(graph, {i.name: i for i in graph.initializer})
    for dim in graph.input[0].type.tensor_type.shape.dim[2:]:
        dim.dim_value = SIDE
    graph.output[0].type.tensor_type.shape.dim[1].dim_value = sum((SIDE // cell) ** 2 for cell in (8, 16, 32))
    ranges = balance(model, images)
    del graph.value_info[:]
    plan = HERE / "yolox_nano_256.tgrs"
    with tempfile.TemporaryDirectory() as tmp:
        onnx.save(onnx.shape_inference.infer_shapes(model), f"{tmp}/float.onnx")
        quantize_static(f"{tmp}/float.onnx", f"{tmp}/int8.onnx", Reader(images), quant_format=QuantFormat.QDQ,
                        per_channel=True, activation_type=QuantType.QInt8, weight_type=QuantType.QInt8,
                        extra_options={"TensorQuantOverrides": {name: [{
                            "quant_type": QuantType.QInt8, "rmin": np.float32(low), "rmax": np.float32(high)}]
                            for name, (low, high) in ranges.items()}})
        subprocess.run(["tigris", "compile", f"{tmp}/int8.onnx", "-m", "348K", "--int8-io",
                        "-f", "4M", "-o", plan], check=True)
        subprocess.run(["tigris", "codegen", plan, "--backend", "cmsis-nn", "--format", "core",
                        "-o", f"{tmp}/model.c", "--header", HERE / "model.h"], check=True)
        shutil.copy(f"{tmp}/model_kernels.h", HERE)
        files = sorted((HERE / "photos").glob("*.jpg"))
        checksums, pixels = [], [square(p) for p in files]
        for k, photo in enumerate(pixels):
            np.save(f"{tmp}/in.npy", (photo[None, :, :, ::-1].astype(np.int16) - 128).astype(np.int8))
            subprocess.run(["tigris", "run", plan, "--input", f"{tmp}/in.npy", "--output", f"{tmp}/{k}.npy"],
                           check=True, stdout=subprocess.DEVNULL)
            checksums.append(zlib.crc32(np.load(f"{tmp}/{k}.npy").tobytes()))
    (HERE / "photos.rgb").write_bytes(b"".join(p.tobytes() for p in pixels))
    names = ", ".join(f'"{p.stem.replace("_", " ")}"' for p in files)
    labels = ",\n    ".join(", ".join(f'"{x}"' for x in LABELS[k:k + 8]) for k in range(0, 80, 8))
    (HERE / "data.h").write_text(f"""/* Written by convert.py. */
#pragma once
#include <stdint.h>

#define SIDE {SIDE}
#define LABEL_COUNT {len(LABELS)}
#define PHOTO_COUNT {len(files)}

extern const uint8_t g_plan[], g_plan_end[];
extern const uint8_t g_photos[PHOTO_COUNT][SIDE * SIDE * 3];

static const char *const photo_names[] = {{{names}}};
static const uint32_t expected_crc[] = {{{", ".join(f"0x{c:08x}u" for c in checksums)}}};
static const char *const labels[] = {{
    {labels}}};
""")


if __name__ == "__main__":
    main()
