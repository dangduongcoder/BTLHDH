#!/usr/bin/env python3
"""Convert a balanced subset of MNIST IDX files to DigitKNN's headerless CSV."""

import argparse
import csv
import gzip
import math
from pathlib import Path
import random
import struct


SIDE = 28
PIXELS = SIDE * SIDE
INK_BOX_SIDE = 20
LABELS = 10


def read_idx(path):
    if path.suffix == ".gz":
        with gzip.open(path, "rb") as file:
            return file.read()
    return path.read_bytes()


def read_mnist(images_path, labels_path):
    images = read_idx(images_path)
    labels = read_idx(labels_path)
    image_magic, image_count, height, width = struct.unpack_from(">IIII", images)
    label_magic, label_count = struct.unpack_from(">II", labels)
    if (image_magic, label_magic, height, width) != (2051, 2049, SIDE, SIDE):
        raise ValueError("Expected MNIST IDX image and label files with 28×28 images.")
    if (
        image_count != label_count
        or len(images) != 16 + image_count * PIXELS
        or len(labels) != 8 + label_count
    ):
        raise ValueError("The IDX files have different sample counts or invalid lengths.")
    labels = labels[8:]
    if any(label >= LABELS for label in labels):
        raise ValueError("Each MNIST label must be a digit from 0 to 9.")
    return memoryview(images)[16:], labels


def round_like_cpp(value):
    # std::lround rounds positive halfway cases up, unlike Python's round().
    whole = math.floor(value)
    return whole + (value - whole >= 0.5)


def normalize(image):
    """Match digits::Normalize in DigitCore.cpp for a 28×28 source image."""
    ink = [divmod(index, SIDE) for index, value in enumerate(image) if value]
    if not ink:
        return None

    top = min(y for y, _ in ink)
    left = min(x for _, x in ink)
    height = max(y for y, _ in ink) - top + 1
    width = max(x for _, x in ink) - left + 1
    scale = INK_BOX_SIDE / max(width, height)
    out_width = max(1, round_like_cpp(width * scale))
    out_height = max(1, round_like_cpp(height * scale))
    offset_x = (SIDE - out_width) // 2
    offset_y = (SIDE - out_height) // 2
    result = bytearray(PIXELS)

    for y in range(out_height):
        y0, y1 = y * height / out_height, (y + 1) * height / out_height
        for x in range(out_width):
            x0, x1 = x * width / out_width, (x + 1) * width / out_width
            total = 0.0
            for source_y in range(int(y0), math.ceil(y1)):
                overlap_y = min(y1, source_y + 1) - max(y0, source_y)
                for source_x in range(int(x0), math.ceil(x1)):
                    overlap_x = min(x1, source_x + 1) - max(x0, source_x)
                    pixel = image[(top + source_y) * SIDE + left + source_x]
                    total += pixel * overlap_x * overlap_y
            area = (x1 - x0) * (y1 - y0)
            result[(offset_y + y) * SIDE + offset_x + x] = round_like_cpp(total / area)
    return result


def select_samples(images, labels, per_digit, seed):
    indices = list(range(len(labels)))
    random.Random(seed).shuffle(indices)
    counts = [0] * LABELS
    samples = []
    for index in indices:
        label = labels[index]
        if counts[label] >= per_digit:
            continue
        raw = images[index * PIXELS : (index + 1) * PIXELS]
        pixels = normalize(raw)
        if pixels is None:
            continue
        samples.append((index, label, pixels))
        counts[label] += 1
        if len(samples) == per_digit * LABELS:
            return samples

    raise ValueError(f"Not enough nonempty images for {per_digit} samples per digit: {counts}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("images", type=Path, help="MNIST images (.idx or .gz)")
    parser.add_argument("labels", type=Path, help="Matching MNIST labels (.idx or .gz)")
    parser.add_argument("--per-digit", type=int, default=50)
    parser.add_argument("--seed", type=int, default=42)
    parser.add_argument("--output", type=Path, default=Path(__file__).with_name("mnist_demo.csv"))
    args = parser.parse_args()
    if args.per_digit < 1:
        parser.error("--per-digit must be positive")

    try:
        images, labels = read_mnist(args.images, args.labels)
        samples = select_samples(images, labels, args.per_digit, args.seed)
        with args.output.open("x", encoding="ascii", newline="") as file:
            writer = csv.writer(file, lineterminator="\n")
            writer.writerows((label, *pixels) for _, label, pixels in samples)
    except (OSError, ValueError, EOFError, struct.error) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")

    print(f"Wrote {len(samples)} samples ({args.per_digit} per digit) to {args.output}")


if __name__ == "__main__":
    main()
