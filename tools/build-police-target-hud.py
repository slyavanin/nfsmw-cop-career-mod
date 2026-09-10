#!/usr/bin/env python3
"""Author the pursuit-target and patrol-request FNG and standalone JDLZ archive.

Uses stock HUD objects/resources; does not modify or install the game archive.
Requires the sibling nfsmw-speed-exe-disassebly/tools/fngtool.py parser.
"""
from pathlib import Path
import argparse
import runpy
import struct
import sys

TOOLS = Path(__file__).resolve().parent
sys.path.insert(0, str(TOOLS.parent.parent / 'nfsmw-speed-exe-disassebly/tools'))
import fngtool as fng


def chunk(tag, payload):
    return tag + struct.pack('<I', len(payload)) + payload


def prop(tag, payload):
    return tag.encode('ascii') + struct.pack('<H', len(payload)) + payload


def hash_name(name):
    value = 0xFFFFFFFF
    for c in name.upper().encode('ascii'):
        value = (value * 33 + c) & 0xFFFFFFFF
    return value


def build(data):
    package = next(p for p in fng.find_packages(data) if p.name == 'HUD_SingleRace.fng')
    source = package.data
    report = fng.package_report(package)
    objects = {o['name_hash']: o for o in report['objects']}
    chunks = {c.tag: c for _, c in fng.walk_chunks(source, fng.chunk_at(source, 0))
              if c.tag in (b'RsNm', b'RsRq')}
    names = report['resource_names']
    selected = [0, names.index('FONT_MW_BODY.ffn'), names.index('White16x16.bmp')]
    requests = chunks[b'RsRq']
    count = struct.unpack_from('<I', source, requests.data_offset)[0]
    if requests.data_size != 4 + count * 24:
        raise ValueError('unsupported resource-request layout')
    resource_names = bytearray()
    resource_requests = bytearray(struct.pack('<I', len(selected)))
    for index in selected:
        entry = bytearray(source[requests.data_offset + 4 + index * 24:
                                 requests.data_offset + 4 + (index + 1) * 24])
        struct.pack_into('<I', entry, 4, len(resource_names))
        resource_names += names[index].encode('ascii') + b'\0'
        resource_requests += entry

    # Known script-list terminator: Sh, descriptor id, and zero script count.
    empty_script = chunk(b'Scrp', bytes.fromhex('53681000b3441700000000000000000000000000'))

    def node(template_hash, name, object_id, parent, resource, xy, scale,
             text=False, z=0.0, color=(255, 255, 255, 255), literal=None):
        values = {p['tag']: bytes.fromhex(p['hex']) for p in objects[template_hash]['properties']}
        values['Oh'] = struct.pack('<I', hash_name(name))
        # Initially hidden, including the graphic: no first-frame flash.
        values['OP'] = struct.pack('<IIII', object_id, hash_name(name), 0x40000001, resource)
        values.pop('PA', None)
        if parent is not None:
            values['PA'] = struct.pack('<I', parent)
        visual = bytearray(values['SA'])
        # Match the stock white text's SA values: four 32-bit components
        # in the 0..255 range, NOT four packed ARGB colors. Keep parent
        # groups neutral too, since their tint affects the children.
        struct.pack_into('<IIII', visual, 0, *color)
        struct.pack_into('<fff', visual, 0x10, 0, 0, 0)
        struct.pack_into('<fff', visual, 0x1C, *xy, z)
        struct.pack_into('<fff', visual, 0x28, 0, 0, 0)
        struct.pack_into('<ffff', visual, 0x34, 1, *scale, 1)
        values['SA'] = bytes(visual)
        if text:
            values.update(St=b'\0\0', Sb=struct.pack('<I', 64),
                          Sj=struct.pack('<I', 1), Sl=bytes(4), Sw=bytes(4),
                          SH=struct.pack('<I', 15))
            if literal is not None:
                values['St'] = literal.encode('utf-16-le') + b'\0\0'
        ordered = ['Ot', 'Oh', 'OP', 'PA']
        ordered += [k for k in values if k not in ordered]
        return chunk(b'FOb\xea', chunk(b'ObjD', b''.join(prop(k, values[k]) for k in ordered if k in values)) + empty_script)

    root, layout = 0x43500001, 0x43500002
    children = b''.join([
        node(0xAB9C1D4D, 'COPPLAYER_PANEL', root, None, 0, (0, 0), (1, 1), z=92.5),
        # Position relative to the native pursuit-board root; style is authored here.
        node(0xAB9C1D4D, 'COPPLAYER_LAYOUT', layout, root, 0, (6, 140), (.75, .75)),
        node(0x814918CA, 'COPPLAYER_TARGET', 0x43500003, layout, 1, (0, -12), (1, 1), text=True, z=19),
        # Text placement is its font origin, not its bottom edge. Leave room
        # for the complete glyph height before drawing the separator.
        node(0x4E4566E5, 'COPPLAYER_LINE', 0x43500004, layout, 2, (0, 14), (200, 1.5), z=6),
        # Independent viewport group: patrol has no visible pursuit board.
        node(0xAB9C1D4D, 'COPPLAYER_REQUEST', 0x43500010, None, 0, (0, 130), (.75, .75), z=92.5),
        node(0x4E4566E5, 'COPPLAYER_REQUEST_BACK', 0x43500011, 0x43500010, 2,
             (0, 0), (310, 96), z=1, color=(12, 20, 28, 220)),
        node(0x4E4566E5, 'COPPLAYER_REQUEST_LINE', 0x43500012, 0x43500010, 2,
             (0, -43), (310, 3), z=6, color=(64, 180, 255, 255)),
        node(0x814918CA, 'COPPLAYER_REQUEST_TITLE', 0x43500013, 0x43500010, 1,
             (0, -38), (1, 1), text=True, z=19, literal='SPEEDING DETECTED'),
        node(0x814918CA, 'COPPLAYER_REQUEST_TARGET', 0x43500014, 0x43500010, 1,
             (0, -12), (1, 1), text=True, z=19),
        node(0x814918CA, 'COPPLAYER_REQUEST_ACTION', 0x43500015, 0x43500010, 1,
             (0, 14), (1, 1), text=True, z=19, color=(64, 180, 255, 255)),
    ])
    name = b'CopPlayerHUD.fng\0'
    path = b'Global\\FEng_Screens\\Stripped\\CopPlayerHUD.fng\0'
    header = struct.pack('<6I', 0x20000, 0, len(selected), 3, len(name), len(path)) + name + path
    body = (chunk(b'PkHd', header) + chunk(b'TypS', struct.pack('<6I', 5, 68, 1, 84, 2, 68)) +
            chunk(b'Res\xcc', chunk(b'RsNm', resource_names) + chunk(b'RsRq', resource_requests)) +
            chunk(b'Obj\xcc', chunk(b'Butn', bytes(4)) + children) +
            chunk(b'Targ', prop('Tc', bytes(4))))
    return chunk(struct.pack('<I', fng.FNG_MAGIC), chunk(b'FEn\xe7', body))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('container', type=Path)
    parser.add_argument('--output-dir', type=Path, required=True)
    args = parser.parse_args()
    codec = runpy.run_path(str(TOOLS / 'build-police-hud-lzc.py'), run_name='codec')
    data = args.container.read_bytes()
    if data.startswith(b'JDLZ'):
        data = codec['decode_jdlz'](data)
    package = build(data)
    archive = codec['encode_jdlz'](package)
    args.output_dir.mkdir(parents=True, exist_ok=True)
    (args.output_dir / 'CopPlayerHUD.fng').write_bytes(package)
    (args.output_dir / 'CopPlayerHUD.lzc').write_bytes(archive)
    print('Authored grouped CopPlayerHUD.fng and CopPlayerHUD.lzc')


if __name__ == '__main__':
    main()
