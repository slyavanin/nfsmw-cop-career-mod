#!/usr/bin/env python3
"""Build a standalone JDLZ v2 LZC containing one raw FNG bChunk.

The codec follows the two interleaved flag streams consumed by speed.exe's
JdlzV2Decompress at 0x0064DB40.  Using the real match encoder is important for
large FNG packages: a historical literal-only approximation produced streams
that passed its own simplified decoder but overran the game's output buffer.
"""

from __future__ import annotations

import argparse
import struct
from pathlib import Path


FNG_CHUNK_IDS = {0x00030203, 0x00030210}


def decode_jdlz(stream: bytes) -> bytes:
    if len(stream) < 0x10 or stream[:8] != b"JDLZ\x02\x10\x00\x00":
        raise ValueError("invalid JDLZ v2 header")
    output_size, compressed_size = struct.unpack_from("<II", stream, 8)
    if compressed_size < 0x10 or compressed_size != len(stream):
        raise ValueError("compressed-size field does not match file size")
    output = bytearray(output_size)
    read_pos = 0x10
    write_pos = 0
    primary_flags = 1
    secondary_flags = 1
    while read_pos < compressed_size and write_pos < output_size:
        if primary_flags == 1:
            primary_flags = stream[read_pos] + 0x100
            read_pos += 1
        if secondary_flags == 1:
            if read_pos >= compressed_size:
                raise ValueError("truncated JDLZ secondary flags")
            secondary_flags = stream[read_pos] + 0x100
            read_pos += 1
        if primary_flags & 1:
            if read_pos + 2 > compressed_size:
                raise ValueError("truncated JDLZ match")
            first, second = stream[read_pos : read_pos + 2]
            read_pos += 2
            if secondary_flags & 1:
                length = second | ((first & 0xF0) << 4)
                length += 3
                distance = (first & 0x0F) + 1
            else:
                distance = second | ((first & 0xE0) << 3)
                distance += 17
                length = (first & 0x1F) + 3
            if distance > write_pos or write_pos + length > output_size:
                raise ValueError("invalid JDLZ match")
            for _ in range(length):
                output[write_pos] = output[write_pos - distance]
                write_pos += 1
            secondary_flags >>= 1
        else:
            if read_pos >= compressed_size:
                raise ValueError("truncated JDLZ literal")
            output[write_pos] = stream[read_pos]
            read_pos += 1
            write_pos += 1
        primary_flags >>= 1
    if write_pos != output_size:
        raise ValueError(
            f"JDLZ output ended at {write_pos} of {output_size} bytes"
        )
    return bytes(output)


def validate_native_decoder_consumption(stream: bytes) -> int:
    """Mirror speed.exe 0x0064DB40 until compressed bytes are exhausted.

    Returns the number of zero flag bytes missing at the physical tail.  The
    game refreshes exhausted flag registers even after producing the declared
    output size, whereas common library decoders stop as soon as output is
    complete.  A missing refresh byte therefore reads arbitrary memory and can
    turn into one final out-of-bounds match.
    """
    output_size, compressed_size = struct.unpack_from("<II", stream, 8)
    if compressed_size != len(stream) or compressed_size < 0x12:
        raise ValueError("invalid native JDLZ bounds")
    read_pos = 0x12
    remaining = compressed_size - 0x12
    write_pos = 0
    primary_flags = stream[0x10] + 0x100
    secondary_flags = stream[0x11] + 0x100
    while remaining > 0:
        if primary_flags & 1:
            if remaining < 2 or read_pos + 2 > compressed_size:
                raise ValueError("native decoder sees a truncated match")
            first, second = stream[read_pos : read_pos + 2]
            read_pos += 2
            remaining -= 2
            if secondary_flags & 1:
                length = second | ((first & 0xF0) << 4)
                length += 3
                distance = (first & 0x0F) + 1
            else:
                distance = second | ((first & 0xE0) << 3)
                distance += 17
                length = (first & 0x1F) + 3
            if distance > write_pos or write_pos + length > output_size:
                raise ValueError("native decoder would overrun its output buffer")
            write_pos += length
            secondary_flags >>= 1
        else:
            if read_pos >= compressed_size:
                raise ValueError("native decoder sees a truncated literal")
            read_pos += 1
            remaining -= 1
            if write_pos < output_size:
                write_pos += 1
        primary_flags >>= 1
        missing_tail_flags = 0
        if primary_flags == 1:
            if remaining == 0:
                missing_tail_flags += 1
            else:
                primary_flags = stream[read_pos] + 0x100
                read_pos += 1
                remaining -= 1
        if secondary_flags == 1:
            if remaining <= missing_tail_flags:
                missing_tail_flags += 1
            else:
                secondary_flags = stream[read_pos] + 0x100
                read_pos += 1
                remaining -= 1
        if missing_tail_flags:
            return missing_tail_flags
    if write_pos != output_size:
        raise ValueError(
            f"native JDLZ output ended at {write_pos} of {output_size} bytes"
        )
    return 0


def make_native_safe(stream: bytes) -> bytes:
    result = bytearray(stream)
    while True:
        missing = validate_native_decoder_consumption(bytes(result))
        if not missing:
            return bytes(result)
        result.extend(b"\0" * missing)
        struct.pack_into("<I", result, 12, len(result))


def encode_jdlz(
    payload: bytes,
    hash_size: int = 0x2000,
    max_search_depth: int = 16,
) -> bytes:
    if hash_size <= 0 or hash_size & (hash_size - 1):
        raise ValueError("hash_size must be a positive power of two")
    if not payload:
        return b"JDLZ\x02\x10\x00\x00" + struct.pack("<II", 0, 0x10)

    output = bytearray(len(payload) + ((len(payload) + 7) // 8) + 0x20)
    hash_positions = [0] * hash_size
    hash_chain = [0] * len(payload)
    output[:8] = b"JDLZ\x02\x10\x00\x00"
    out_pos = 0x10
    primary_pos = out_pos
    out_pos += 1
    secondary_pos = out_pos
    out_pos += 1
    primary_bit = 2
    secondary_bit = 1
    primary_flags = 0
    secondary_flags = 0
    output[out_pos] = payload[0]
    out_pos += 1
    in_pos = 1

    while in_pos < len(payload):
        remaining = len(payload) - in_pos
        best_length = 2
        best_distance = 0
        if remaining >= 3:
            value = (
                -0x1A1
                * (
                    payload[in_pos]
                    ^ ((payload[in_pos + 1] ^ (payload[in_pos + 2] << 4)) << 4)
                )
            ) & (hash_size - 1)
            match_pos = hash_positions[value]
            hash_positions[value] = in_pos
            hash_chain[in_pos] = match_pos
            previous = in_pos
            for _ in range(max_search_depth):
                distance = in_pos - match_pos
                if distance > 2064 or match_pos >= previous:
                    break
                maximum = min(remaining, 4098 if distance <= 16 else 34)
                if best_length >= maximum:
                    break
                length = 0
                while (
                    length < maximum
                    and payload[in_pos + length] == payload[match_pos + length]
                ):
                    length += 1
                if length > best_length:
                    best_length = length
                    best_distance = distance
                previous = match_pos
                match_pos = hash_chain[match_pos]

        if best_length >= 3:
            primary_flags |= primary_bit
            in_pos += best_length
            encoded_length = best_length - 3
            if best_distance < 17:
                secondary_flags |= secondary_bit
                output[out_pos] = (
                    (best_distance - 1) | ((encoded_length >> 4) & 0xF0)
                )
                output[out_pos + 1] = encoded_length & 0xFF
            else:
                distance = best_distance - 17
                output[out_pos] = encoded_length | ((distance >> 3) & 0xE0)
                output[out_pos + 1] = distance & 0xFF
            out_pos += 2
            secondary_bit <<= 1
        else:
            output[out_pos] = payload[in_pos]
            out_pos += 1
            in_pos += 1

        primary_bit <<= 1
        if primary_bit == 0x100:
            output[primary_pos] = primary_flags
            primary_flags = 0
            primary_pos = out_pos
            out_pos += 1
            primary_bit = 1
        if secondary_bit == 0x100:
            output[secondary_pos] = secondary_flags
            secondary_flags = 0
            secondary_pos = out_pos
            out_pos += 1
            secondary_bit = 1

    if secondary_bit > 1:
        output[secondary_pos] = secondary_flags
    elif secondary_pos == out_pos - 1:
        out_pos = secondary_pos
    if primary_bit > 1:
        output[primary_pos] = primary_flags
    elif primary_pos == out_pos - 1:
        out_pos = primary_pos
    struct.pack_into("<II", output, 8, len(payload), out_pos)
    return make_native_safe(bytes(output[:out_pos]))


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

    archive = encode_jdlz(package)
    if decode_jdlz(archive) != package:
        raise SystemExit("JDLZ round-trip validation failed")
    if validate_native_decoder_consumption(archive) != 0:
        raise SystemExit("JDLZ native-consumption validation failed")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(archive)
    print(
        f"wrote {args.output}: {len(package)} bytes -> "
        f"{len(archive)} bytes (JDLZ v2)"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
