"""Check all carryable IDs against the decompilation and the USA 1.1 ordering table."""
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path('tools').resolve()))
from disc import body_program, open_disc
from inventory import BASE, ITEMS, inventory_data, item_text
from prepare_assets import indexed_tim

upstream, cue, data = map(Path, sys.argv[1:])
header = (upstream / "include/bodyprog/items/items.h").read_text()
ids = {int(n): key for key, n in re.findall(r"InvItemId_(\w+)\s*=\s*(\d+)", header)
       if int(n) >= 32 and not key.startswith("Cutscene")}
ids[71] = "GordonKey"
catalog = Path("source/item_catalog.def").read_text()
entries = re.findall(r"ITEM\((\w+), (\d+), (\w+), (\d+), ([01])\)", catalog)
assert len(entries) == len(ids) == 75
assert sorted(int(row[3]) for row in entries) == list(range(75))
with open_disc(cue) as disc:
    body = body_program(disc)
    for key, number, kind, order, enabled in entries:
        item = int(number)
        assert ids[item] == key and body[0x80025EB0-BASE+item-32] == int(order)
        assert item_text(body, 0x800ADB60, item-32, 32)[0]
        assert item_text(body, 0x800ADE6C, item-32, 96)[0]
        assert (item in ITEMS) == bool(int(enabled))
    assert inventory_data(disc, body, indexed_tim) == (data / 'inventory.dat').read_bytes()
print(f"Verified {len(entries)} IDs, ordering, names, descriptions and {len(ITEMS)} packaged tiles.")
