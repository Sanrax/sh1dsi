"""Check the shared overlay IDs and the packaged subset against the pinned USA build."""
from pathlib import Path
import re
import sys

sys.path.insert(0, str(Path("tools").resolve()))

from prepare_assets import body_program, open_disc
from environment import room_environments
from room import MAP_NAMES, ROUTE_OVERLAYS, camera_roads, map_interactions, map_transitions

upstream, cue, data = map(Path, sys.argv[1:])
reference = (upstream / "include/bodyprog/map/map.h").read_text()
expected = re.findall(r"MapIdx_(MAP\w_S\d\d)\s*=\s*(\d+)", reference)
assert expected == [(name, str(i)) for i, name in enumerate(MAP_NAMES)]
runtime = Path("source/map_overlay.h").read_text()
ids = re.findall(r"Map(\w)S(\d\d)\s*=\s*(\d+)", runtime)
assert expected == [(f"MAP{area}_S{scene}", index) for area, scene, index in ids]
with open_disc(cue) as disc:
    for file, convert in (("camera", camera_roads), ("interactions", map_interactions),
                          ("transitions", map_transitions),
                          ("environment", lambda d: room_environments(d, body_program(d)))):
        assert (data / f"{file}.dat").read_bytes() == convert(disc), file
print(f"Verified {len(expected)} overlay IDs and {len(ROUTE_OVERLAYS)} packaged overlays.")
