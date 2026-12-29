"""Puts the icons from history-icons.png (undo, redo, history) into the atlas main.png in res/copy/data.sfs.

Nothing else in the archive changes, so it can be run again on a version of data.sfs from another branch. The place in
the atlas comes from the order of Gfx16Icons in WapMap/globals.h. Requires Pillow.
"""
import io
import os
import re
import struct

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ARCHIVE = os.path.join(ROOT, 'res', 'copy', 'data.sfs')
HEADER, ENTRY, MEMBER = 118, 73, 70


def read_entries(data):
    assert data[:3] == b'SFS'
    count = struct.unpack_from('<I', data, 94)[0]
    base = HEADER + count * ENTRY
    entries = []
    for i in range(count):
        name, size, offset, directory = struct.unpack_from('<64sIIB', data, HEADER + i * ENTRY)
        assert directory == 0, 'only an archive without directories is supported'
        start = base + offset
        entries.append((name.rstrip(b'\0'), data[start:start + MEMBER], data[start + MEMBER:start + MEMBER + size]))
    return entries


def add_icons(png):
    source = open(os.path.join(ROOT, 'WapMap', 'globals.h'), encoding='utf-8').read()
    names = re.findall(r'\bIcon16_\w+', re.search(r'enum Gfx16Icons \{(.*?)Gfx16Icons_Count', source, re.S)[1])
    first = names.index('Icon16_Undo')
    assert names[first:first + 3] == ['Icon16_Undo', 'Icon16_Redo', 'Icon16_History'] and first + 3 <= 120

    atlas = Image.open(io.BytesIO(png)).convert('RGBA')
    icons = Image.open(os.path.join(ROOT, 'tools', 'history-icons.png')).convert('RGBA')
    for i in range(3):
        index = first + i
        atlas.paste(icons.crop((i * 16, 0, i * 16 + 16, 16)), (index % 40 * 16, 16 + index // 40 * 16))
    output = io.BytesIO()
    atlas.save(output, 'PNG', optimize=True)
    return output.getvalue()


data = open(ARCHIVE, 'rb').read()
entries = []
for name, member, content in read_entries(data):
    if name == b'main.png':
        content = add_icons(content)
        member = struct.pack('<64sIBB', name, len(content), 0, 0)
    entries.append((name, member, content))

header = bytearray(data[:HEADER])
struct.pack_into('<I', header, 88, sum(len(content) + MEMBER + 72 for _, _, content in entries))
table, body, offset = b'', b'', 0
for name, member, content in entries:
    table += struct.pack('<64sIIB', name, len(content), offset, 0)
    body += member + content
    offset += len(member) + len(content)
rebuilt = bytes(header) + table + body + b'\xff'

for old, new in zip(read_entries(data), read_entries(rebuilt), strict=True):
    assert old[0] == new[0] and (old == new or old[0] == b'main.png')
with open(ARCHIVE, 'wb') as output:
    output.write(rebuilt)
print('data.sfs: %d files, the icons are in main.png' % len(entries))
