"""Place both medallions and return alive with the normal courtyard encounter active."""

from contextlib import contextmanager
import math
import os
from pathlib import Path
import time

from school_replay import ACTION, BACK, CHEMICAL, GOLD, SILVER, SOUTH

COURTYARD = 23
SUN_PLACED, MOON_PLACED = 512, 1024


def wait_until(condition, timeout):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if condition():
            return True
        time.sleep(.014)
    return False


def find_main_ram(pid, fd, signatures):
    # A loaded savestate may leave heap copies. The live mapping is aligned.
    probe, code = next(iter(signatures.items()))
    page_bytes = os.sysconf("SC_PAGE_SIZE")
    with Path(f"/proc/{pid}/maps").open() as maps:
        for line in maps:
            region, permissions, *_ = line.split()
            if not permissions.startswith("rw"):
                continue
            first, last = (int(addr, 16) for addr in region.split("-"))
            if last - first < 16 * 1024**2:
                continue
            try:
                data = os.pread(fd, min(last - first, 64 * 1024**2), first)
            except OSError:
                continue
            match = data.find(code, probe)
            while match >= 0:
                base = first + match - probe
                if base % page_bytes == 0 and all(
                    os.pread(fd, len(value), base + pos) == value for pos, value in signatures.items()
                ):
                    return base
                match = data.find(code, match + 1)
    return None


class CourtyardControls:
    def __init__(self, replay):
        self.replay = replay

    def read(self, name):
        return self.replay.read(name)[0]

    def position(self):
        return self.read("x"), self.read("z")

    def key(self, key, down):
        replay = self.replay
        code = replay.x11.XKeysymToKeycode(replay.display, ord(key))
        assert replay.xtest.XTestFakeKeyEvent(replay.display, code, down, 0)
        replay.x11.XFlush(replay.display)

    @contextmanager
    def hold(self, *keys):
        for key in keys:
            self.key(key, 1)
        try:
            yield
        finally:
            for key in reversed(keys):
                self.key(key, 0)

    def tap(self, key):
        with self.hold(key):
            time.sleep(.044)
        time.sleep(.014)

    def turn(self, heading, tolerance=49):
        def error():
            return (heading - self.read("yaw") + 2048) % 4096 - 2048

        for _ in range(4):
            delta = error()
            if abs(delta) <= tolerance:
                return
            with self.hold("d" if delta > 0 else "a"):
                if wait_until(lambda: abs(error()) <= tolerance, 1.65):
                    return
        raise AssertionError(("courtyard turn", heading, self.position(), self.read("yaw")))

    def move(self, x, z, tolerance, room=COURTYARD):
        for _ in range(12):
            here_x, here_z = self.position()
            dx, dz = x - here_x, z - here_z
            distance = math.hypot(dx, dz)
            assert self.read("current") == room and self.read("harryHealth") > 0
            if distance <= tolerance:
                return
            self.turn(round(math.atan2(dx, dz) * 4096 / math.tau))
            running = distance > 3300
            keys = (BACK, "w") if running else ("w",)
            run_time = min(3, max(.14, distance / (10800 if running else 5900)))
            with self.hold(*keys):
                wait_until(lambda: math.dist((x, z), self.position()) <= tolerance*.9, run_time)
        raise AssertionError(("courtyard waypoint", x, z, self.position()))

    def place(self, x, z, heading, flag):
        for _ in range(3):
            self.move(x, z, 460)
            self.turn(heading, 44)
            self.tap("f")  # Select uses the item for the nearby slot.
            for _ in range(16):
                if self.read("placed") & flag:
                    self.replay.log_step("placed medallion", flag, self.position(), flush=True)
                    return
                time.sleep(.224)
                self.tap(BACK)
        raise AssertionError(("medallion placement", flag, self.position(), self.read("yaw")))


def complete_courtyard(replay, items):
    # Locate RAM before entering so snapshot I/O does not give the enemies
    # extra time to move while Harry lines up with a slot.
    controls = CourtyardControls(replay)
    assert not controls.read("placed")
    controls.move(-75000, -278800, 520)
    controls.move(-62520, -278740, 540)
    controls.place(-57753, -283033, 1024, MOON_PLACED)
    controls.move(-59030, -277760, 600)
    controls.place(-49971, -275661, 2048, SUN_PLACED)
    controls.move(-66969, -278937, 760)
    controls.move(-80281, -278937, 620)
    controls.move(-80691, -280920, 490)
    controls.turn(2048, 68)
    controls.tap(ACTION)
    escaped = replay.wait(lambda frame: frame.room == SOUTH, timeout=4)
    assert controls.read("placed") == SUN_PLACED | MOON_PLACED
    expected = {k: v for k, v in items.items() if k not in (GOLD, SILVER)}
    assert escaped.health > 0 and escaped.items == expected, escaped
    assert not set(escaped.items).intersection((CHEMICAL, GOLD, SILVER)), escaped
    replay.log_step("returned to the south hall with both slots filled", escaped, flush=True)
    return escaped.items
