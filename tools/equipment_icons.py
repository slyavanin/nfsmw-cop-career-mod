"""Convert generated RGBA artwork to MW texture packs (requires Pillow 11.2+)."""
from io import BytesIO
from pathlib import Path
import struct

from PIL import Image, ImageOps


# Texture name, HUD decoration suffix, source artwork.
ICONS = (
    ('CPA_EQUIPMENT_SPIKES', 'SPIKES_ICON', 'spike-strip.png'),
    ('CPA_EQUIPMENT_BLOCK', 'ROADBLOCK_ICON', 'roadblock.png'),
)


def bin_hash(name):
    value = 0xFFFFFFFF
    for char in name.upper().encode('ascii'):
        value = (value * 33 + char) & 0xFFFFFFFF
    return value


def texture_data(path):
    with Image.open(path) as source:
        rgba = source.convert('RGBA')
    bounds = rgba.getchannel('A').point(lambda alpha: 255 if alpha > 32 else 0).getbbox()
    if bounds is None:
        raise ValueError(f'{path}: empty icon')
    # Keep the original proportions and alpha. The square texture maps to a
    # square FEng quad; artwork occupies its central, wide band above the keys.
    content = ImageOps.contain(rgba.crop(bounds), (60, 34), Image.Resampling.LANCZOS)
    canvas = Image.new('RGBA', (64, 64))
    canvas.paste(content, ((64 - content.width) // 2, (64 - content.height) // 2))
    output = BytesIO()
    canvas.save(output, format='DDS', pixel_format='DXT3')
    dds = output.getvalue()
    if len(dds) != 128 + 4096 or dds[84:88] != b'DXT3':
        raise ValueError('expected one 64x64 DXT3 mip')
    return dds[128:]


def build_texture_packs(assets: Path):
    # Reuse the project's GlobalLib-authored, single-texture MW pack layout.
    # Each pack stays 0x1300 bytes, preserving the native pixel-data alignment
    # when multiple packs precede the FNG in the same resource archive.
    template = (assets / 'PoliceCareerIcon.bin').read_bytes()
    expected_chunks = {
        0: (0xB3300000, 4856), 0x40: (0xB3310000, 320),
        0x48: (0x33310001, 124), 0xCC: (0x33310002, 8),
        0xDC: (0x33310004, 124), 0x160: (0x33310005, 32),
        0x200: (0xB3320000, 4344), 0x208: (0x33320001, 24),
        0x280: (0x33320002, 4216),
    }
    if (len(template) != 0x1300
            or any(struct.unpack_from('<II', template, offset) != value
                   for offset, value in expected_chunks.items())
            or struct.unpack_from('<HH', template, 0x128) != (64, 64)
            or template[0x17C:0x180] != b'DXT3'):
        raise ValueError('unsupported PoliceCareerIcon.bin template')
    packs = bytearray()
    for texture, _, filename in ICONS:
        pack = bytearray(template)
        key = bin_hash(texture)
        pack[0x54:0x70] = texture.encode('ascii').ljust(28, b'\0')
        struct.pack_into('<I', pack, 0xB0, key)  # pack info key
        struct.pack_into('<I', pack, 0x21C, key)  # pack data key
        struct.pack_into('<I', pack, 0xD4, key)  # sorted single-entry hash table
        pack[0xF0:0x108] = texture.encode('ascii').ljust(24, b'\0')
        struct.pack_into('<I', pack, 0x108, key)  # TextureInfo::NameHash
        pack[0x300:] = texture_data(assets / 'generated/equipment' / filename)
        packs += pack
    return bytes(packs)
