#!/usr/bin/env python3
"""Build a standalone JDLZ v2 LZC containing one raw FNG bChunk.

The encoder intentionally emits literals only.  The result is slightly larger
than an optimized JDLZ stream but is deterministic, dependency-free, and uses
the exact wrapper accepted by speed.exe's native 0x00650350 dispatcher.
"""

from __future__ import annotations

import argparse
import struct
from pathlib import Path


FNG_CHUNK_IDS = {0x00030203, 0x00030210}


def encode_jdlz_literals(payload: bytes) -> bytes:
    body = bytearray()
    body.append(0)  # First primary flag byte: eight literals.
    body.append(0)  # Secondary flags are read once and unused without matches.
    for offset in range(0, len(payload), 8):
        if offset:
            body.append(0)
        body.extend(payload[offset : offset + 8])

    size = 0x10 + len(body)
    return (
        b"JDLZ\x02\x10\x00\x00"
        + struct.pack("<II", len(payload), size)
        + body
    )


def decode_jdlz_literals(stream: bytes) -> bytes:
    if len(stream) < 0x12 or stream[:8] != b"JDLZ\x02\x10\x00\x00":
        raise ValueError("invalid JDLZ v2 header")
    output_size, compressed_size = struct.unpack_from("<II", stream, 8)
    if compressed_size != len(stream):
        raise ValueError("compressed-size field does not match file size")
    cursor = 0x10
    cursor += 1  # first primary flags
    cursor += 1  # secondary flags
    output = bytearray()
    while len(output) < output_size:
        count = min(8, output_size - len(output))
        output.extend(stream[cursor : cursor + count])
        cursor += count
        if len(output) < output_size:
            if stream[cursor] != 0:
                raise ValueError("literal stream contains a match flag")
            cursor += 1
    return bytes(output)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("package", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()

    package = args.package.read_bytes()
    if len(package) < 8:
        raise SystemExit("input is shorter than a bChunk header")
    chunk_id, payload_size = struct.unpack_from("<II", package)
    if chunk_id not in FNG_CHUNK_IDS:
        raise SystemExit(f"unsupported FNG bChunk id 0x{chunk_id:08X}")
    if payload_size + 8 != len(package):
        raise SystemExit("FNG bChunk size field does not match input length")

    archive = encode_jdlz_literals(package)
    if decode_jdlz_literals(archive) != package:
        raise SystemExit("JDLZ round-trip validation failed")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(archive)
    print(
        f"wrote {args.output}: {len(package)} bytes -> "
        f"{len(archive)} bytes (JDLZ v2)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
