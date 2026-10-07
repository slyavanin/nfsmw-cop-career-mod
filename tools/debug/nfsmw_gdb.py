"""Load the installed ASI at its WineDBG-reported address in Linux GDB."""

import json
from pathlib import Path
import struct
import xml.etree.ElementTree as ET

import gdb


def libraries(connection):
    data = bytearray()
    while True:
        reply = connection.send_packet(f"qXfer:libraries:read::{len(data):x},1000")
        if reply[:1] not in (b"m", b"l"):
            raise gdb.GdbError("WineDBG did not return its module list")
        data.extend(reply[1:])
        if reply[:1] == b"l":
            return ET.fromstring(data)
        if len(reply) == 1 or len(data) > 16 * 1024 * 1024:
            raise gdb.GdbError("Invalid WineDBG module list")


class AsiSymbols(gdb.Command):
    """Load DWARF symbols from the installed CopPlayerAlly.asi through WineDBG."""

    def __init__(self):
        super().__init__("cpa-asi-symbols", gdb.COMMAND_FILES)

    def invoke(self, argument, from_tty):
        self.dont_repeat()
        inferior = gdb.selected_inferior()
        connection = inferior.connection
        if not isinstance(connection, gdb.RemoteTargetConnection):
            raise gdb.GdbError("Connect to the WineDBG proxy first")
        for module in libraries(connection).findall("library"):
            path = Path(module.attrib["name"])
            if path.name.lower() == "copplayerally.asi":
                break
        else:
            raise gdb.GdbError("CopPlayerAlly.asi is not loaded in speed.exe")
        data = path.read_bytes()
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        if (data[:2] != b"MZ" or data[pe:pe + 4] != b"PE\0\0"
                or struct.unpack_from("<H", data, pe + 4)[0] != 0x14C
                or struct.unpack_from("<H", data, pe + 24)[0] != 0x10B):
            raise gdb.GdbError("Expected a Windows x86 PE32 ASI")
        count, = struct.unpack_from("<H", data, pe + 6)
        optional_size, = struct.unpack_from("<H", data, pe + 20)
        preferred, = struct.unpack_from("<I", data, pe + 52)
        headers_size, = struct.unpack_from("<I", data, pe + 84)
        table = pe + 24 + optional_size
        symbols, symbol_count = struct.unpack_from("<II", data, pe + 12)
        strings = symbols + symbol_count * 18
        sections = []
        for index in range(count):
            offset = table + index * 40
            name = data[offset:offset + 8].rstrip(b"\0")
            if name.startswith(b"/"):
                start = strings + int(name[1:])
                name = data[start:data.index(b"\0", start)]
            rva, = struct.unpack_from("<I", data, offset + 12)
            sections.append((name, rva))
        if b".debug_info" not in dict(sections):
            raise gdb.GdbError("Installed ASI has no DWARF symbols. Install Debug or "
                               "RelWithDebInfo and restart the game")
        # WineDBG 11 reads only 0x400 header bytes when reporting segments.
        # A section entry crossing that boundary can have a bogus address.
        # Derive the base from .text, then verify the complete header below.
        segments = module.findall("segment")
        text_index = next((index for index, (name, _) in enumerate(sections)
                           if name == b".text"), None)
        if text_index is None or text_index >= len(segments):
            raise gdb.GdbError("WineDBG did not report the ASI .text section")
        base = (int(segments[text_index].attrib["address"], 16)
                - sections[text_index][1])
        if not 0 < headers_size <= len(data):
            raise gdb.GdbError("Invalid ASI header size")
        header = bytearray(inferior.read_memory(base, headers_size))
        # Wine adjusts ImageBase in the mapped header during relocation.
        header[pe + 52:pe + 56] = data[pe + 52:pe + 56]
        if header != data[:headers_size]:
            raise gdb.GdbError("Loaded ASI differs from the file on disk; restart speed.exe")
        gdb.execute(f"add-symbol-file {json.dumps(str(path))} -o {base - preferred}",
                    from_tty=False)
        gdb.write(f"[CPA] ASI symbols loaded: {path}; base=0x{base:08x}\n")


AsiSymbols()
