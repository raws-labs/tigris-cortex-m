"""Remove the PAD layers of the published model: python fold_padding.py IN OUT

Each PAD adds one row and one column of zeros for the convolution behind it. That
convolution can add them itself when its padding is SAME instead of VALID. The
file is edited in place, so only the Python standard library is needed.
"""
import struct
import sys

PAD, CONV_2D, DEPTHWISE_CONV_2D = 34, 3, 4
SAME, VALID = 0, 1

data = bytearray(open(sys.argv[1], "rb").read())


def u32(at):
    return struct.unpack_from("<I", data, at)[0]


def follow(at):
    return at + u32(at)


def field(table, index):
    """Position of a table's field, or None if the file leaves it out."""
    vtable = table - struct.unpack_from("<i", data, table)[0]
    size = struct.unpack_from("<H", data, vtable)[0]
    slot = 4 + 2 * index
    offset = struct.unpack_from("<H", data, vtable + slot)[0] if slot < size else 0
    return table + offset if offset else None


def vector(table, index):
    """Position of a vector's first element and its length."""
    at = follow(field(table, index))
    return at + 4, u32(at)


def ints(table, index):
    at, count = vector(table, index)
    return struct.unpack_from(f"<{count}i", data, at)


model = follow(0)
codes, _ = vector(model, 1)
buffers, _ = vector(model, 4)
subgraph = follow(vector(model, 2)[0])
tensors, _ = vector(subgraph, 0)
operators, count = vector(subgraph, 3)
layers = [follow(operators + 4 * i) for i in range(count)]


def kind(layer):
    index = field(layer, 0)
    code = field(follow(codes + 4 * (u32(index) if index else 0)), 0)
    return data[code] if code else 0


kept = []
for i, layer in enumerate(layers):
    if kind(layer) != PAD:
        kept.append(layer)
        continue
    source, amounts = ints(layer, 1)
    at, size = vector(follow(buffers + 4 * u32(field(follow(tensors + 4 * amounts), 2))), 0)
    assert struct.unpack_from(f"<{size // 4}i", data, at) == (0, 0, 0, 1, 0, 1, 0, 0)
    conv = layers[i + 1]
    options = follow(field(conv, 4))
    assert kind(conv) in (CONV_2D, DEPTHWISE_CONV_2D) and data[field(options, 0)] == VALID
    assert ints(conv, 1)[0] == ints(layer, 2)[0]
    data[field(options, 0)] = SAME
    struct.pack_into("<i", data, vector(conv, 1)[0], source)

struct.pack_into("<I", data, operators - 4, len(kept))
for i, layer in enumerate(kept):
    struct.pack_into("<I", data, operators + 4 * i, layer - (operators + 4 * i))
open(sys.argv[2], "wb").write(data)
print(f"removed {count - len(kept)} PAD layers")
