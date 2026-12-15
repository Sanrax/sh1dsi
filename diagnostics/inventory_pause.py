"""Check the room inspector's active arena fight using only DSi keys."""
import argparse
from pathlib import Path
import tempfile
import time

from school_courtyard import CourtyardControls
from school_replay import ACTION, BACK, FORMATS, Replay

WORLD = ("tickFraction", "frameQ12", "geometrySequence", "fireClock", "bossX",
         "bossZ", "bossFrame", "health", "harryHealth")
FORMATS.update({key: "i" for key in WORLD})
FORMATS.update(scan="I", equipped="B", magazines="3I", firearmPhase="B", firearmAge="I")


def verify(replay):
    controls = CourtyardControls(replay)

    def world():
        return tuple(controls.read(key) for key in WORLD)

    time.sleep(1.8)
    for _ in range(3):
        replay.press("e")
    replay.press("s")
    replay.press(ACTION)
    time.sleep(1.6)
    assert replay.frame().room == 51
    before = world()
    with controls.hold("e"):
        time.sleep(.5)
        assert world() != before and controls.read("firearmPhase")
        replay.press("Return")
        time.sleep(.2)
        paused = world()
        age = controls.read("firearmAge")
        scan = controls.read("scan")
        time.sleep(1.3)
        assert paused == world() and age == controls.read("firearmAge")
        assert scan != controls.read("scan")
        for _ in range(list(replay.frame().items).index(162)):
            replay.press("d")
        replay.press(ACTION)
        assert not controls.read("equipped") and world() == paused
        replay.press(ACTION)
        assert controls.read("equipped") == 162 and world() == paused
        replay.press("s")
        assert world() == paused
        replay.press(BACK)
        time.sleep(.5)
        resumed = world()
        assert resumed[0] != paused[0] and resumed[4:7] != paused[4:7]
        assert not controls.read("firearmPhase") and replay.read("magazines")[1] == 6
    print("Status froze the player, boss and fire through equipment changes and resumed on B.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("nds", "elf", "data", "emulator", "config", "mtools", "scratch"):
        parser.add_argument("--" + name, type=lambda p: Path(p).resolve(), required=True)
    parser.add_argument("--nm", default="arm-none-eabi-nm")
    parser.add_argument("--storage", choices=("dldi", "sd"), default="dldi")
    parser.add_argument("--quiet", action="store_true")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(dir=args.scratch) as work, Replay(args, Path(work)) as replay:
        verify(replay)
