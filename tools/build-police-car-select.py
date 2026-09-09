#!/usr/bin/env python3
"""Derive Police_Car_Select.fng from the stock Car_Select.fng package.

The stock controller resolves several groups by hash, so their root objects
remain present.  Their complete object branches receive zero authored alpha;
this removes the racer-only presentation while preserving the object contract
expected by speed.exe's native Car Select controller.
"""

from __future__ import annotations

import argparse
import struct
from pathlib import Path


FENG_FILES = 0x00030203
FENG_CONTAINER = 0xE76E4546
PACKAGE_HEADER = 0x64486B50
OBJECT_TABLE = 0xCC6A624F
OBJECT_WRAPPER = 0xEA624F46
OBJECT_DATA = 0x446A624F

STOCK_NAME = "Car_Select.fng"
POLICE_NAME = "Police_Car_Select.fng"
POLICE_SOURCE = r"Global\FEng_Screens\Stripped\Police_Car_Select.fng"

# Heat level, impound/tow-truck status, Sell Car controls, the authored debug
# vehicle name and the civilian manufacturer plaque. Challenge-Series police
# presets do not carry valid retail manufacturer metadata, so leaving the
# latter branch active displays an unrelated Mitsubishi logo.
REMOVED_BRANCH_HASHES = {
    0xF2492598,
    0x75721326,
    0xD42F677B,
    0xE0CB0567,
    0xB270BCB0,
}


def u16(data: bytes | bytearray, offset: int) -> int:
    return struct.unpack_from("<H", data, offset)[0]


def u32(data: bytes | bytearray, offset: int) -> int:
    return struct.unpack_from("<I", data, offset)[0]


def chunk_end(data: bytes | bytearray, offset: int) -> int:
    end = offset + 8 + u32(data, offset + 4)
    if offset < 0 or end > len(data) or end < offset + 8:
        raise ValueError(f"invalid bChunk at 0x{offset:X}")
    return end


def children(data: bytes | bytearray, begin: int, end: int):
    cursor = begin
    while cursor < end:
        if cursor + 8 > end:
            raise ValueError(f"truncated child bChunk at 0x{cursor:X}")
        child_end = chunk_end(data, cursor)
        if child_end > end:
            raise ValueError(f"child bChunk exceeds parent at 0x{cursor:X}")
        yield cursor, child_end
        cursor = child_end
    if cursor != end:
        raise ValueError("child bChunk alignment mismatch")


def replace_package_header(data: bytearray) -> None:
    if u32(data, 0) != FENG_FILES or u32(data, 4) + 8 != len(data):
        raise ValueError("input is not an unpacked FEngFiles package")
    if u32(data, 8) != FENG_CONTAINER:
        raise ValueError("FEng container is not the root child")
    feng_end = chunk_end(data, 8)
    package_offset = 16
    if u32(data, package_offset) != PACKAGE_HEADER:
        raise ValueError("PkHd is not the first FEng child")
    package_end = chunk_end(data, package_offset)
    current_name = bytes(data[0x30:]).split(b"\0", 1)[0]
    if current_name == POLICE_NAME.encode("ascii"):
        return
    if current_name != STOCK_NAME.encode("ascii"):
        raise ValueError("input package is not stock Car_Select.fng")

    payload_prefix = bytes(data[package_offset + 8 : package_offset + 0x20])
    name = POLICE_NAME.encode("ascii") + b"\0"
    source = POLICE_SOURCE.encode("ascii") + b"\0"
    header_payload = bytearray(payload_prefix + name + source)
    while len(header_payload) & 3:
        header_payload.append(0)
    struct.pack_into("<I", header_payload, 0x10, len(name))
    struct.pack_into("<I", header_payload, 0x14, len(source))
    replacement = (
        struct.pack("<II", PACKAGE_HEADER, len(header_payload)) +
        header_payload
    )
    delta = len(replacement) - (package_end - package_offset)
    data[package_offset:package_end] = replacement
    struct.pack_into("<I", data, 4, u32(data, 4) + delta)
    struct.pack_into("<I", data, 12, u32(data, 12) + delta)
    if feng_end + delta != len(data):
        raise ValueError("renamed package size is inconsistent")


def hide_removed_branches(data: bytearray) -> int:
    feng_end = chunk_end(data, 8)
    object_table = None
    for offset, end in children(data, 16, feng_end):
        if u32(data, offset) == OBJECT_TABLE:
            object_table = (offset, end)
            break
    if object_table is None:
        raise ValueError("Obj table not found")

    objects: list[dict[str, int | None]] = []
    table_offset, table_end = object_table
    for wrapper, wrapper_end in children(data, table_offset + 8, table_end):
        if u32(data, wrapper) != OBJECT_WRAPPER:
            continue
        for object_data, object_end in children(data, wrapper + 8, wrapper_end):
            if u32(data, object_data) != OBJECT_DATA:
                continue
            item: dict[str, int | None] = {
                "id": None, "hash": None, "parent": None, "alpha": None
            }
            cursor = object_data + 8
            while cursor < object_end:
                if cursor + 4 > object_end:
                    raise ValueError("truncated ObjD property")
                tag = u16(data, cursor)
                size = u16(data, cursor + 2)
                payload = cursor + 4
                if payload + size > object_end:
                    raise ValueError("ObjD property exceeds object")
                if tag == int.from_bytes(b"OP", "little") and size >= 8:
                    item["id"] = u32(data, payload)
                    item["hash"] = u32(data, payload + 4)
                elif tag == int.from_bytes(b"PA", "little") and size >= 4:
                    item["parent"] = u32(data, payload)
                elif tag == int.from_bytes(b"SA", "little") and size >= 16:
                    item["alpha"] = payload + 12
                cursor = payload + size
            objects.append(item)
            break

    by_id = {
        int(item["id"]): item for item in objects if item["id"] is not None
    }
    root_ids = {
        int(item["id"]) for item in objects
        if item["id"] is not None and item["hash"] in REMOVED_BRANCH_HASHES
    }
    if len(root_ids) != len(REMOVED_BRANCH_HASHES):
        found = {int(item["hash"]) for item in objects if item["hash"] in REMOVED_BRANCH_HASHES}
        missing = REMOVED_BRANCH_HASHES - found
        raise ValueError(
            "missing stock Car_Select branch(es): " +
            ", ".join(f"0x{value:08X}" for value in sorted(missing))
        )

    hidden = 0
    for item in objects:
        current = item
        visited: set[int] = set()
        belongs = False
        while current is not None:
            object_id = current["id"]
            if object_id is not None and int(object_id) in root_ids:
                belongs = True
                break
            parent = current["parent"]
            if parent is None or int(parent) in visited:
                break
            visited.add(int(parent))
            current = by_id.get(int(parent))
        if belongs and item["alpha"] is not None:
            struct.pack_into("<I", data, int(item["alpha"]), 0)
            hidden += 1
    if hidden < len(root_ids):
        raise ValueError("removed branches have no editable alpha properties")
    return hidden


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stock_fng", type=Path)
    parser.add_argument("output_fng", type=Path)
    args = parser.parse_args()

    data = bytearray(args.stock_fng.read_bytes())
    replace_package_header(data)
    hidden = hide_removed_branches(data)
    if u32(data, 4) + 8 != len(data):
        raise SystemExit("output root bChunk size validation failed")
    args.output_fng.parent.mkdir(parents=True, exist_ok=True)
    args.output_fng.write_bytes(data)
    print(
        f"wrote {args.output_fng}: {len(data)} bytes, "
        f"authored alpha removed from {hidden} objects"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
