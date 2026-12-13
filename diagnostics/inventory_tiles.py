"""Check the local inventory pack against the shared notebook font and LCD bounds."""
from pathlib import Path
import struct
import sys

directory = Path(sys.argv[1])
font = (directory / 'notebook.dat').read_bytes()[132:216]
data = (directory / 'inventory.dat').read_bytes()
tile = struct.Struct('<B3x32s96s1200s')
magic, count = struct.unpack_from('<4sI', data)
assert magic == b'SHUI' and 0 < count <= 128 and len(data) == 2504+count*tile.size
assert 0 < max(data[392:2504]) <= 48


def width(text):
    return (2*sum(font[c-39] if 39 <= c <= 122 else 6 for c in text)+1)//3


previous = 0
for item, name, text, icon in tile.iter_unpack(data[2504:]):
    assert item > previous and name[-1] == text[-1] == 0
    previous = item
    lines = text.rstrip(b'\0').splitlines()
    assert width(name.rstrip(b'\0')) <= 144 and 1 <= len(lines) <= 3
    assert all(width(line) <= 240 for line in lines)
    assert any(icon) and all(c == 0 or 49 <= c < 192 for c in icon)
print(f'Checked {count} inventory tiles, portrait, names, descriptions and palette ranges.')
