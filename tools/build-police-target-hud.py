#!/usr/bin/env python3
"""Author the pursuit-target and patrol-request FNG and standalone JDLZ archive.

Uses stock HUD objects and embeds equipment textures; does not install assets.
Requires the sibling nfsmw-speed-exe-disassebly/tools/fngtool.py parser.
"""
from pathlib import Path
import argparse
import runpy
import struct
import sys
from equipment_icons import ICONS, build_texture_packs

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
    selected = [0, names.index('FONT_MW_BODY.ffn'), names.index('White16x16.bmp'),
                names.index('BasePoly.tga'), names.index('Time_Backing.tga')]
    requests = chunks[b'RsRq']
    count = struct.unpack_from('<I', source, requests.data_offset)[0]
    if requests.data_size != 4 + count * 24:
        raise ValueError('unsupported resource-request layout')
    resource_names = bytearray()
    resource_count = len(selected) + len(ICONS)
    resource_requests = bytearray(struct.pack('<I', resource_count))
    for index in selected:
        entry = bytearray(source[requests.data_offset + 4 + index * 24:
                                 requests.data_offset + 4 + (index + 1) * 24])
        struct.pack_into('<I', entry, 4, len(resource_names))
        resource_names += names[index].encode('ascii') + b'\0'
        resource_requests += entry
    for texture, _, _ in ICONS:
        # Native type-1 resource binding strips the path/extension and hashes
        # the uppercase basename; it must match TextureInfo::NameHash.
        resource_requests += struct.pack('<6I', hash_name(texture), len(resource_names), 1, 0, 0, 0)
        resource_names += (texture + '.tga').encode('ascii') + b'\0'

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
        # FEng stores four 32-bit BGRA channels (stock timer: 115,195,255,255).
        red, green, blue, alpha = color
        struct.pack_into('<IIII', visual, 0, blue, green, red, alpha)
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
    race_root = 0x43500100
    # Native row/header graphics use z around 200; text at 19 lies in front.
    race_nodes = [
        node(0xAB9C1D4D, 'COPPLAYER_RACE', race_root, None, 0, (210, -190), (.72, .72), z=650),
        node(0x4FDDD64C, 'COPPLAYER_RACE_BACK', race_root + 1, race_root, 3,
             (0, 100), (210, 260), z=220, color=(0, 0, 0, 185)),
        node(0x861B2B3C, 'COPPLAYER_RACE_ACCENT', race_root + 2, race_root, 4,
             (0, -5), (210, 52), z=200, color=(255, 255, 255, 235)),
    ]
    for index, name in enumerate(['TITLE', 'COUNT', 'ACTION']):
        race_nodes.append(node(0x814918CA, 'COPPLAYER_RACE_' + name,
            race_root + 3 + index, race_root, 1, (0, [-22, 2, 206][index]),
            (.85, .85), text=True, z=19, color=(225, 174, 100, 255)))
    race_nodes.append(node(0x814918CA, 'COPPLAYER_RACE_HINT',
        race_root + 6, race_root, 1, (0, 228), (.7, .7),
        text=True, z=19, color=(205, 205, 195, 255)))
    for index in range(8):
        race_nodes.append(node(0x814918CA, 'COPPLAYER_RACE_ROW_' + str(index),
            race_root + 16 + index, race_root, 1, (0, 28 + index * 22),
            (.75, .75), text=True, z=19, color=(0, 0, 0, 255)))
    for index in range(8):
        race_nodes.append(node(0x4FDDD64C, 'COPPLAYER_RACE_BACK_' + str(index),
            race_root + 48 + index, race_root, 3, (0, 38 + index * 22),
            (210, 21), z=180, color=(205, 205, 195, 210)))
    race_nodes.extend([
        node(0x4FDDD64C, 'COPPLAYER_RACE_SELECTED', race_root + 32, race_root, 3,
             (0, 38), (210, 21), z=170, color=(220, 159, 60, 225)),
        node(0x4E4566E5, 'COPPLAYER_RACE_PROGRESS', race_root + 33, race_root, 2,
             (0, 198), (190, 3), z=18, color=(225, 174, 100, 255)),
    ])
    result_root = 0x43500200
    race_nodes.extend([
        node(0xAB9C1D4D, 'COPPLAYER_RESULTS', result_root, None, 0, (0, -110), (1, 1), z=650),
        node(0x4E4566E5, 'COPPLAYER_RESULTS_BACK', result_root + 1, result_root, 2,
             (0, 100), (580, 310), z=1, color=(12, 14, 16, 255)),
        node(0x4E4566E5, 'COPPLAYER_RESULTS_ACCENT', result_root + 2, result_root, 2,
             (0, -52), (580, 3), z=6, color=(255, 195, 115, 255)),
    ])
    for index, name in enumerate(['TITLE', 'COUNT', 'ACTION']):
        race_nodes.append(node(0x814918CA, 'COPPLAYER_RESULTS_' + name,
            result_root + 3 + index, result_root, 1, (0, [-35, -5, 226][index]),
            (.9, .9), text=True, z=19, color=(255, 195, 115, 255)))
    for index in range(8):
        race_nodes.append(node(0x814918CA, 'COPPLAYER_RESULTS_ROW_' + str(index),
            result_root + 16 + index, result_root, 1, (0, 30 + index * 24),
            (.8, .8), text=True, z=19))
    # Mirror card centers around the tachometer axis in the current HUD layout
    # (calibrated from the in-game screenshot). Keep both cards at the same Y.
    weapon_left_x = 260
    tachometer_center_x = 327
    weapon_positions = ((weapon_left_x, 42), (2 * tachometer_center_x - weapon_left_x, 42))
    # Two equipment cards; keep names in sync with WeaponHUD::CardHash.
    # FEng uses smaller Z for foreground (stock text Z=19, backing Z=199).
    # Keep a compact depth range instead of pushing the group to Z=650.
    weapon_group_z = 92.5
    weapon_back_z = 30
    weapon_track_z = 20
    weapon_icon_z = 10
    weapon_text_z = 9
    for slot in range(2):
        # Compact icon card; key/ammo inside, centered caption below the backing.
        weapon_root = 0x43500300 + slot * 0x100
        prefix = "COPPLAYER_WEAPON" if slot == 0 else "COPPLAYER_WEAPON_2"
        race_nodes.extend([
            node(0xAB9C1D4D, prefix, weapon_root, None, 0,
                 weapon_positions[slot], (.68, .68), z=weapon_group_z),
            node(0x4E4566E5, prefix + '_BACK', weapon_root + 1, weapon_root, 2,
                 (0, 0), (46, 34), z=weapon_back_z, color=(8, 10, 12, 245)),
            node(0x4E4566E5, prefix + '_ACCENT', weapon_root + 3, weapon_root, 2,
                 (-22, 0), (1.5, 34), z=weapon_icon_z, color=(255, 195, 115, 255)),
            node(0x814918CA, prefix + '_TITLE', weapon_root + 4, weapon_root, 1,
                 (-12, 5), (.52, .52), text=True, z=weapon_text_z),
            node(0x814918CA, prefix + '_USES', weapon_root + 5, weapon_root, 1,
                 (10, 5), (.56, .56), text=True, z=weapon_text_z, color=(255, 195, 115, 255)),
            node(0x814918CA, prefix + '_STATUS', weapon_root + 6, weapon_root, 1,
                 (0, 21), (.54, .54), text=True, z=weapon_text_z, color=(255, 255, 255, 255)),
            node(0x4E4566E5, prefix + '_TRACK', weapon_root + 7, weapon_root, 2,
                 (0, 15), (42, 2), z=weapon_track_z, color=(65, 60, 45, 255)),
            # Text keeps its own dark backing below the narrow icon card.
            node(0x4E4566E5, prefix + '_CAPTION_BACK', weapon_root + 8, weapon_root, 2,
                 (0, 25), (64, 14), z=weapon_back_z, color=(8, 10, 12, 245)),
        ])
        for index, (_, suffix, _) in enumerate(ICONS):
            race_nodes.append(node(0x4E4566E5, prefix + '_' + suffix,
                weapon_root + 16 + index, weapon_root, len(selected) + index,
                (0, -6), (36, 36), z=weapon_icon_z))
        # Authored local coordinates avoid moving a runtime render-state outside
        # its transformed parent. Each segment represents 1/12 of recharge.
        for index in range(12):
            race_nodes.append(node(0x4E4566E5, prefix + '_PROGRESS_' + str(index),
                weapon_root + 32 + index, weapon_root, 2,
                (-21 + (index + .5) * 42 / 12, 15), (42 / 12 - 1, 2),
                z=weapon_icon_z, color=(255, 195, 115, 255)))
    children += b''.join(race_nodes)
    name = b'CopPlayerHUD.fng\0'
    path = b'Global\\FEng_Screens\\Stripped\\CopPlayerHUD.fng\0'
    header = struct.pack('<6I', 0x20000, 0, resource_count, 3, len(name), len(path)) + name + path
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
    textures = build_texture_packs(TOOLS.parent / 'assets')
    archive = codec['encode_jdlz'](textures + package)
    args.output_dir.mkdir(parents=True, exist_ok=True)
    (args.output_dir / 'CopPlayerHUD.fng').write_bytes(package)
    (args.output_dir / 'CopPlayerHUD.lzc').write_bytes(archive)
    print('Authored grouped CopPlayerHUD.fng and CopPlayerHUD.lzc')


if __name__ == '__main__':
    main()
