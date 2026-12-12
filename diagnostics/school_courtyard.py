"""Place both medallions and return alive with the normal courtyard encounter active."""

from contextlib import contextmanager
import math
import os
from pathlib import Path
import struct
import subprocess as sp
import time

from school_replay import ACTION, BACK, CHEMICAL, EAST, GOLD, LANDING, SILVER, SOUTH, UPPER_NORTH

COURTYARD = 23
SUN_PLACED, MOON_PLACED = 512, 1024


def enter_courtyard(replay, items):
    replay.go(-242483, 404250, 275)
    replay.go(-260700, 404250, 480)
    replay.go(-260800, 398130, 310)
    replay.turn(2048)
    replay.door(UPPER_NORTH, (-118374, 789299, 2048), items)
    replay.go(-118374, 784384, 390)
    replay.go(-62670, 784384, 290)
    replay.turn(1024)
    replay.door(EAST, (-208896, 292864, 1024), items)
    replay.go(-204800, 292864, 630)
    replay.go(-204800, 174600, 510)
    replay.turn(1024)
    replay.press("w", 3)
    for _ in range(10):
        landing = replay.frame()
        if landing.room == LANDING:
            break
        replay.press("w", .24)
    else:
        raise AssertionError(("east stair descent", landing))
    assert (landing.x, landing.z, landing.yaw) == (454656, 188006, 3072), landing
    time.sleep(1.1)
    replay.go(442900, 188000, 600)
    replay.go(442900, 201100, 480)
    replay.go(438200, 201100, 320)
    replay.turn(3072)
    replay.door(SOUTH, (611123, 81920, 3072), items)
    replay.go(573440, 81920, 520)
    replay.go(573440, 93400, 260)
    replay.turn(0)
    replay.door(COURTYARD, (-80691, -280576, 0), items)


def wait_until(condition, timeout):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        if condition():
            return True
        time.sleep(.014)
    return False


def find_main_ram(pid, fd, snapshot, offsets):
    # Match three pieces of the ROM's resident code against the emulator's
    # own snapshot. Linux permits a parent to read the child it launched.
    start = 36  # First byte of main RAM in the NDSG section.
    image = snapshot.read_bytes()
    signatures = {pos: image[start + pos:start + pos + 64] for pos in (0x4000, 0x5000, 0x6000)}
    assert all(signature and any(signature) for signature in signatures.values())
    # The emulator can retain heap copies of recently loaded savestates.
    # Its live mapping is page-aligned and must match the current pose.
    for name in ("current", "x", "z", "yaw", "placed"):
        pos = offsets[name]
        length = 1 if name == "current" else 4
        signatures[pos] = image[start + pos:start + pos + length]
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
    raise RuntimeError("Could not locate the melonDS ARM9 RAM mapping")


class CourtyardControls:
    formats = {"current": "B", "x": "i", "z": "i", "yaw": "i", "harryHealth": "i", "placed": "I"}

    def __init__(self, replay, fd):
        self.replay, self.fd = replay, fd
        self.offsets = {}
        output = sp.check_output([replay.args.nm, "-an", replay.args.elf], text=True)
        for line in output.splitlines():
            fields = line.split()
            if len(fields) == 3 and fields[2] in self.formats:
                address, _, name = fields
                assert name not in self.offsets, name
                self.offsets[name] = int(address, 16) - 0x02000000
        assert self.offsets.keys() == self.formats.keys(), self.offsets.keys()
        self.base = find_main_ram(replay.proc.pid, fd, replay.snapshot, self.offsets)

    def read(self, name):
        fmt = "<" + self.formats[name]
        address = self.base + self.offsets[name]
        return struct.unpack(fmt, os.pread(self.fd, struct.calcsize(fmt), address))[0]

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
                    print("placed medallion", flag, self.position(), flush=True)
                    return
                time.sleep(.224)
                self.tap(BACK)
        raise AssertionError(("medallion placement", flag, self.position(), self.read("yaw")))


def complete_courtyard(replay, items):
    # Locate RAM before entering so snapshot I/O does not give the enemies
    # extra time to move while Harry lines up with a slot.
    replay.frame()
    with Path(f"/proc/{replay.proc.pid}/mem").open("rb", buffering=0) as memory:
        controls = CourtyardControls(replay, memory.fileno())
        enter_courtyard(replay, items)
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
    assert escaped.health > 0 and escaped.items == items, escaped
    assert all(escaped.items[item] == 1 for item in (CHEMICAL, GOLD, SILVER)), escaped
    print("returned to the south hall with both slots filled", escaped, flush=True)
