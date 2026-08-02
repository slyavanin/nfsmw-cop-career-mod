#!/usr/bin/env python3
"""Build a sharp 128x128 monochrome Police Career PNG and DXT3 DDS."""

from __future__ import annotations

import pathlib
import struct
import subprocess
import sys


SIZE = 128
CONTENT_SIZE = 112


def png_dimensions(data: bytes) -> tuple[int, int]:
    if data[:8] != b"\x89PNG\r\n\x1a\n" or data[12:16] != b"IHDR":
        raise ValueError("input must be a PNG image")
    return struct.unpack(">II", data[16:24])


def run_ffmpeg(arguments: list[str], payload: bytes | None = None) -> bytes:
    result = subprocess.run(
        ["ffmpeg", "-v", "error", *arguments],
        input=payload,
        stdout=subprocess.PIPE,
        check=True,
    )
    return result.stdout


def normalize_source(path: pathlib.Path) -> tuple[bytes, int, int, tuple[int, int, int, int]]:
    width, height = png_dimensions(path.read_bytes())
    rgba = run_ffmpeg([
        "-i", str(path), "-f", "rawvideo", "-pix_fmt", "rgba", "pipe:1"
    ])
    normalized = bytearray(len(rgba))
    left, top, right, bottom = width, height, -1, -1
    for pixel in range(width * height):
        offset = pixel * 4
        red, green, blue, alpha = rgba[offset:offset + 4]
        luminance = max(red, green, blue)
        output_alpha = (luminance * alpha + 127) // 255
        normalized[offset:offset + 4] = bytes((255, 255, 255, output_alpha))
        if output_alpha > 8:
            x = pixel % width
            y = pixel // width
            left = min(left, x)
            top = min(top, y)
            right = max(right, x)
            bottom = max(bottom, y)
    if right < left or bottom < top:
        raise ValueError("source icon has no visible pixels")
    return bytes(normalized), width, height, (left, top, right, bottom)


def resize_icon(
    rgba: bytes,
    width: int,
    height: int,
    bounds: tuple[int, int, int, int],
) -> bytes:
    left, top, right, bottom = bounds
    crop_width = right - left + 1
    crop_height = bottom - top + 1
    scale = min(CONTENT_SIZE / crop_width, CONTENT_SIZE / crop_height)
    target_width = max(1, round(crop_width * scale))
    target_height = max(1, round(crop_height * scale))
    pad_x = (SIZE - target_width) // 2
    pad_y = (SIZE - target_height) // 2
    filter_graph = (
        f"crop={crop_width}:{crop_height}:{left}:{top},"
        f"scale={target_width}:{target_height}:flags=lanczos,"
        f"pad={SIZE}:{SIZE}:{pad_x}:{pad_y}:color=0x00000000,format=rgba"
    )
    result = run_ffmpeg([
        "-f", "rawvideo", "-pix_fmt", "rgba",
        "-s", f"{width}x{height}", "-i", "pipe:0",
        "-vf", filter_graph,
        "-frames:v", "1", "-f", "rawvideo", "-pix_fmt", "rgba", "pipe:1",
    ], rgba)
    if len(result) != SIZE * SIZE * 4:
        raise ValueError("ffmpeg returned an unexpected icon size")
    return result


def write_png(path: pathlib.Path, rgba: bytes) -> None:
    subprocess.run([
        "ffmpeg", "-v", "error", "-y",
        "-f", "rawvideo", "-pix_fmt", "rgba",
        "-s", f"{SIZE}x{SIZE}", "-i", "pipe:0",
        "-frames:v", "1", str(path),
    ], input=rgba, check=True)


def thicken_alpha(rgba: bytes) -> bytes:
    """Apply one texel of alpha dilation, matching the bold stock glyphs."""
    output = bytearray(rgba)
    for y in range(SIZE):
        for x in range(SIZE):
            alpha = 0
            for sample_y in range(max(0, y - 1), min(SIZE, y + 2)):
                for sample_x in range(max(0, x - 1), min(SIZE, x + 2)):
                    offset = (sample_y * SIZE + sample_x) * 4
                    alpha = max(alpha, rgba[offset + 3])
            offset = (y * SIZE + x) * 4
            output[offset:offset + 4] = bytes((255, 255, 255, alpha))
    return bytes(output)


def dxt3_data(rgba: bytes) -> bytes:
    output = bytearray()
    for block_y in range(0, SIZE, 4):
        for block_x in range(0, SIZE, 4):
            alpha_nibbles: list[int] = []
            for y in range(4):
                for x in range(4):
                    offset = ((block_y + y) * SIZE + block_x + x) * 4
                    alpha_nibbles.append((rgba[offset + 3] * 15 + 127) // 255)
            for index in range(0, 16, 2):
                output.append(alpha_nibbles[index] | (alpha_nibbles[index + 1] << 4))
            output.extend(struct.pack("<HHI", 0xFFFF, 0xFFFF, 0))
    return bytes(output)


def dds_header() -> bytes:
    header = bytearray(128)
    header[:4] = b"DDS "
    struct.pack_into("<I", header, 0x04, 124)
    struct.pack_into("<I", header, 0x08, 0x000A1007)
    struct.pack_into("<II", header, 0x0C, SIZE, SIZE)
    struct.pack_into("<I", header, 0x14, SIZE * SIZE)
    struct.pack_into("<I", header, 0x18, 1)
    struct.pack_into("<I", header, 0x1C, 1)
    struct.pack_into("<I", header, 0x4C, 32)
    struct.pack_into("<I", header, 0x50, 4)
    header[0x54:0x58] = b"DXT3"
    struct.pack_into("<I", header, 0x6C, 0x00401008)
    return bytes(header)


def main() -> int:
    if len(sys.argv) != 4:
        print(
            "usage: build-police-career-icon.py <source.png> <output.png> <output.dds>",
            file=sys.stderr,
        )
        return 2
    source, output_png, output_dds = map(pathlib.Path, sys.argv[1:])
    rgba, width, height, bounds = normalize_source(source)
    icon = thicken_alpha(resize_icon(rgba, width, height, bounds))
    write_png(output_png, icon)
    output_dds.write_bytes(dds_header() + dxt3_data(icon))
    print(f"built {output_png} and {output_dds}: {SIZE}x{SIZE} DXT3")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
