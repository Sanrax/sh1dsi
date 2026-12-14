"""Check backward jump, midair pause and quick turn at the production piano start."""
import argparse
from pathlib import Path
import tempfile
import time

from school_courtyard import CourtyardControls, wait_until
from school_replay import ACTION, BACK, FORMATS, Replay

FORMATS.update(jumpOffset="i", fallSpeed="i", frameQ12="I")


def verify(replay):
    controls = CourtyardControls(replay)
    time.sleep(2)
    replay.press(ACTION)
    replay.press(ACTION)
    time.sleep(1.6)
    x, z = controls.position()
    yaw = controls.read("yaw")
    assert replay.frame().room == 39 and yaw == 1024

    def airborne():
        return (controls.position(), controls.read("yaw"), controls.read("jumpOffset"),
                controls.read("fallSpeed"), controls.read("frameQ12"))

    with controls.hold(BACK, "s"):
        wait_until(lambda: controls.read("jumpOffset") < -300, 1)
    replay.press("Return")
    time.sleep(.1)
    paused = airborne()
    time.sleep(.55)
    assert paused[2] < 0 and paused == airborne()
    replay.press("Return")
    time.sleep(1)
    (end, row), facing, offset, speed, _ = airborne()
    assert (row, facing, offset, speed) == (z, yaw, 0, 0)
    assert 5600 < x-end < 6100
    with controls.hold("s"):
        time.sleep(.34)
        assert controls.position()[0] < end and not controls.read("jumpOffset")
    time.sleep(.35)
    with controls.hold("q", "s"):
        time.sleep(.14)
    time.sleep(.85)
    assert controls.read("yaw") == (yaw+2048) % 4096
    print(f"Verified {x-end} Q12 units of backward travel, airborne pause, landing, retreat and quick turn.")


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
