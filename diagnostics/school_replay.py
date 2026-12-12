"""Play the production ROM from the piano to an infirmary save in melonDS."""

import argparse
import ctypes as C
from dataclasses import dataclass
import json
import math
import mmap
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess as sp
import sys
import tempfile
import time


ACTION, BACK = "'", "/"
MUSIC, CORRIDOR, EAST, LANDING, SOUTH, INFIRMARY = 39, 32, 31, 12, 13, 9
UPPER_NORTH, LAB, EQUIPMENT = 33, 34, 35
HEALTH_DRINK, FIRST_AID_KIT = 32, 33
CHEMICAL, GOLD, SILVER = 96, 97, 98
FORMATS = {
    "current": "B", "x": "i", "z": "i", "yaw": "i", "harryHealth": "i",
    "collected": "I", "unlocked": "B", "inventory": "80s", "OamMemory": "HH", "assetDir": "I"
}


class KeyEvent(C.Structure):
    _fields_ = [
        ("type", C.c_int), ("serial", C.c_ulong), ("send", C.c_int),
        ("display", C.c_void_p), ("window", C.c_ulong), ("root", C.c_ulong),
        ("child", C.c_ulong), ("time", C.c_ulong), ("x", C.c_int), ("y", C.c_int),
        ("xr", C.c_int), ("yr", C.c_int), ("state", C.c_uint),
        ("keycode", C.c_uint), ("same", C.c_int)
    ]


@dataclass
class Frame:
    room: int
    x: int
    z: int
    yaw: int
    health: int
    collected: int
    latch: int
    items: dict
    cursor: int | None
    drive: bytes


class Replay:
    def __init__(self, args, directory):
        self.args = args
        self.directory = directory
        self.rom = directory / "sh1dsi.nds"
        self.snapshot = self.rom.with_suffix(".ml8")
        self.media = directory / "card.bin"
        self.profile = directory / "config/melonDS"
        self.profile.mkdir(parents=True)
        shutil.copyfile(args.nds, self.rom)
        self.prepare_card()
        self.symbols = {}
        for row in sp.check_output([args.nm, "-an", args.elf], text=True).splitlines():
            fields = row.split()
            if len(fields) == 3 and fields[2] in FORMATS:
                if fields[2] in self.symbols:
                    raise RuntimeError(f"Ambiguous ELF symbol {fields[2]}")
                self.symbols[fields[2]] = int(fields[0], 16) - 0x02000000
        if self.symbols.keys() != FORMATS.keys():
            raise RuntimeError(f"Missing ELF symbols: {FORMATS.keys() - self.symbols.keys()}")
        self.x11 = C.CDLL("libX11.so.6")
        self.x11.XOpenDisplay.restype = C.c_void_p
        self.display = C.c_void_p(self.x11.XOpenDisplay(None))
        if not self.display:
            raise RuntimeError("The replay needs an X11 display")
        self.x11.XSetInputFocus.argtypes = [C.c_void_p, C.c_ulong, C.c_int, C.c_ulong]
        self.xtest = C.CDLL("libXtst.so.6")
        self.xtest.XTestFakeKeyEvent.argtypes = [C.c_void_p, C.c_uint, C.c_int, C.c_ulong]

    def mtools(self, name, *args, **kwargs):
        return sp.run([self.args.mtools / name, "-i", self.media, *args], check=True, **kwargs)

    def prepare_card(self):
        config = self.args.config.read_text()
        if not re.search(r'^ConsoleType = 1$', config, re.M):
            raise RuntimeError("Use a melonDS DSi profile")
        original = self.args.config.parent
        device_files = []

        def copy_device_file(match):
            name, value = match.groups()
            path = Path(json.loads(value))
            if not path.is_absolute():
                path = original / path
            local = self.directory / f"device-{len(device_files)}.bin"
            shutil.copyfile(path, local)
            device_files.append(local)
            return f"{name} = {json.dumps(str(local))}"

        config = re.sub(r'^(NANDPath|FirmwarePath) = ("[^\n]+")$', copy_device_file, config, flags=re.M)
        # Disable folder synchronization and give both modes a private image path.
        for section, storage in [("DSi.SD", "sd"), ("DLDI", "dldi")]:
            active = str(self.args.storage == storage).lower()
            block = (f'[{section}]\nEnable = {active}\nImagePath = {json.dumps(str(self.media))}\n'
                     'FolderSync = false\nReadOnly = false\n\n')
            config, count = re.subn(rf'^\[{re.escape(section)}\]\n.*?(?=^\[|\Z)',
                                    lambda _: block, config, flags=re.M | re.S)
            assert count == 1, section
        keys = {"A": 39, "B": 47, "Up": 87, "Down": 83, "Left": 65, "Right": 68, "Select": 70}
        keyboard = "[Instance0.Keyboard]\n" + "".join(f"{k} = {v}\n" for k, v in keys.items())
        config, count = re.subn(r'^\[Instance0.Keyboard\]\n.*?(?=^\[|\Z)',
                                lambda _: keyboard + "\n", config, flags=re.M | re.S)
        assert count == 1
        (self.profile / "melonDS.toml").write_text(config)
        with self.media.open("wb") as file:
            file.truncate(64 * 1024**2)
        self.mtools("mformat", "::")
        self.mtools("mmd", "::/sh1dsi")
        self.mtools("mcopy", *sorted(self.args.data.glob("*.dat")), "::/sh1dsi")

    def __enter__(self):
        self.log = tempfile.NamedTemporaryFile(dir=self.directory, suffix=".log", delete=False)
        self.proc = sp.Popen([self.args.emulator, self.rom], stdout=self.log, stderr=sp.STDOUT,
                             env={**os.environ, "QT_QPA_PLATFORM": "xcb",
                                  "XDG_CONFIG_HOME": str(self.profile.parent)})
        for _ in range(120):
            rows = sp.check_output(["xwininfo", "-root", "-tree"], text=True).splitlines()
            for row in rows:
                if "melonDS" not in row:
                    continue
                window = row.split()[0]
                prop = sp.check_output(["xprop", "-id", window, "_NET_WM_PID"], text=True)
                if prop.strip().endswith(f"= {self.proc.pid}"):
                    self.window = int(window, 16)
                    time.sleep(1)
                    return self
            if self.proc.poll() is not None:
                break
            time.sleep(.1)
        self.__exit__()
        raise RuntimeError(f"No emulator window. See {self.log.name}")

    def __exit__(self, *_):
        if self.proc.poll() is None:
            self.proc.terminate()
            try:
                self.proc.wait(timeout=3)
            except sp.TimeoutExpired:
                self.proc.kill()
                self.proc.wait()
        self.log.close()

    def press(self, key, hold=.08):
        code = self.x11.XKeysymToKeycode(self.display, ord(key))
        self.x11.XSetInputFocus(self.display, self.window, 2, 0)
        assert self.xtest.XTestFakeKeyEvent(self.display, code, 1, 0)
        self.x11.XFlush(self.display)
        try:
            time.sleep(hold)
        finally:
            assert self.xtest.XTestFakeKeyEvent(self.display, code, 0, 0)
            self.x11.XFlush(self.display)
        time.sleep(.10)

    def frame(self):
        before = self.snapshot.stat().st_mtime_ns if self.snapshot.exists() else 0
        # Read live RAM from Qt's Shift+F8 snapshot in slot eight.
        event = KeyEvent(display=self.display, window=self.window, state=1, same=1,
                         keycode=self.x11.XKeysymToKeycode(self.display, 0xffc5))
        for event_type in (2, 3):
            event.type = event_type
            self.x11.XSendEvent(self.display, self.window, 0, 1 << (event_type - 2), C.byref(event))
            self.x11.XFlush(self.display)
            time.sleep(.05)
        for _ in range(100):
            if self.snapshot.exists():
                stat = self.snapshot.stat()
                if stat.st_mtime_ns != before and stat.st_size > 1 << 24:
                    break
            time.sleep(.02)
        else:
            raise RuntimeError("melonDS did not write a Shift+F8 snapshot")
        with self.snapshot.open("rb") as file, mmap.mmap(file.fileno(), 0, access=mmap.ACCESS_READ) as data:
            assert data[:4] == b"MELN" and data[16:20] == b"NDSG"
            state = {key: struct.unpack_from("<" + fmt, data, 36 + self.symbols[key])
                     for key, fmt in FORMATS.items()}
            pointer, = state["assetDir"]
            offset = 36 + pointer - 0x02000000
            drive = data[offset:offset + 20].split(b"\0", 1)[0] if pointer else b""
        packed, = state["inventory"]
        items = {item: amount for item, amount in zip(packed[::2], packed[1::2]) if item}
        attr0, attr1 = state["OamMemory"]
        cursor = attr1 & 511 if attr0 & 0xf00 == 0xc00 else None
        return Frame(*(state[key][0] for key in ("current", "x", "z", "yaw", "harryHealth",
                                                "collected", "unlocked")), items, cursor, drive)

    def wait(self, predicate, timeout=8):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            state = self.frame()
            if predicate(state):
                return state
        raise AssertionError(state)

    def turn(self, heading, tolerance=34):
        for _ in range(15):
            state = self.frame()
            error = (heading - state.yaw + 2048) % 4096 - 2048
            if abs(error) <= tolerance:
                return
            self.press("d" if error > 0 else "a", max(.032, min(.8, abs(error) / 1820)))
        raise AssertionError(("turn", heading, state))

    def go(self, x, z, tolerance=370):
        for _ in range(25):
            state = self.frame()
            dx, dz = x - state.x, z - state.z
            distance = math.hypot(dx, dz)
            if distance <= tolerance:
                return state
            self.turn(round(math.atan2(dx, dz) * 4096 / math.tau))
            self.press("w", max(.046, min(3, distance / 6200)))
        raise AssertionError(("walk", x, z, state))

    def door(self, dest, pose, items=None):
        self.press(ACTION)
        state = self.wait(lambda s: s.room == dest, timeout=4)
        time.sleep(1.1)
        assert (state.x, state.z, state.yaw) == pose, state
        assert state.items == ({SILVER: 1} if items is None else items) and state.collected & 2, state
        print("entered", state, flush=True)
        return state

    def solve_piano(self):
        drive = b"sd:/sh1dsi" if self.args.storage == "sd" else b"fat:/sh1dsi"
        start = self.wait(lambda s: s.room == MUSIC and s.drive == drive)
        assert not start.items and not start.collected and not start.latch, start
        self.press(ACTION)
        self.press(ACTION)
        with (self.args.data / "piano.dat").open("rb") as file:
            magic, *keys = struct.unpack("<4s11b5B", file.read(20))
        assert magic == b"SHPL"
        boundaries = [-89, *keys[:11], 86]
        for key in keys[11:]:
            target = round(.8 * (160 + (boundaries[key] + boundaries[key + 1] - 1) / 2))
            for _ in range(20):
                cursor = self.wait(lambda s: s.cursor is not None).cursor
                error = target - cursor
                if abs(error) <= 2:
                    break
                self.press("d" if error > 0 else "a", max(.023, min(.25, abs(error) / 121)))
            else:
                raise AssertionError(("piano cursor", target, cursor))
            self.press(ACTION)
            time.sleep(.55)
        self.wait(lambda s: s.cursor is None and s.yaw == 3840)
        time.sleep(7)
        print("piano solved", self.frame(), flush=True)

    def visit_infirmary(self):
        self.go(-405993, 91946, 290)
        self.turn(743)
        self.press(ACTION)
        time.sleep(2.5)
        self.press(BACK)
        time.sleep(1.4)
        state = self.frame()
        assert not state.items and not state.collected, state
        self.press(ACTION)
        time.sleep(2.5)
        self.press(ACTION)
        silver = self.wait(lambda s: s.items.get(SILVER) == 1)
        assert silver.collected & 2, silver
        print("silver pickup", silver, flush=True)
        time.sleep(1.4)
        self.go(-417780, 95437, 330)
        self.turn(0)
        self.door(CORRIDOR, (-116326, 77004, 0))
        self.turn(2048)
        self.door(MUSIC, (-417792, 95437, 2048))
        self.turn(0)
        self.door(CORRIDOR, (-116326, 77004, 0))
        self.go(-116000, 81920, 900)
        self.go(-44300, 81920, 210)
        self.turn(1024)
        self.door(EAST, (-208896, 201113, 1024))
        self.go(-204800, 201100, 800)
        self.go(-204800, 174600, 550)
        self.turn(1024)
        self.press("w", 3)
        for _ in range(10):
            landing = self.frame()
            if landing.room == LANDING:
                break
            self.press("w", .18)
        else:
            raise AssertionError(("east stair descent", landing))
        time.sleep(1.1)
        assert (landing.x, landing.z, landing.yaw) == (454656, 188006, 3072), landing
        assert landing.items == {SILVER: 1} and landing.collected & 2, landing
        print("descended east stairs", landing, flush=True)
        self.go(442900, 188000, 600)
        self.go(442900, 201100, 480)
        self.go(438200, 201100, 320)
        self.turn(3072)
        self.press(ACTION)
        time.sleep(1.5)
        self.press(ACTION)
        latched = self.wait(lambda s: s.latch)
        print("east landing latch", latched, flush=True)
        self.door(SOUTH, (611123, 81920, 3072))
        self.go(591500, 81920, 500)
        self.go(591500, 77000, 350)
        self.turn(2048)
        self.door(INFIRMARY, (233472, 587366, 2048))
        self.turn(0)
        self.door(SOUTH, (591462, 77004, 0))
        self.turn(2048)
        self.door(INFIRMARY, (233472, 587366, 2048))

    def save_infirmary(self):
        self.go(233472, 576130)
        self.go(251350, 576130, 270)
        self.turn(1024)
        saved = self.frame()
        print("infirmary notebook", saved, flush=True)
        self.press(ACTION)
        time.sleep(.5)
        # Reveal and dismiss the introductory note, then select and confirm.
        self.press(ACTION)
        self.press(ACTION)
        self.press(ACTION)
        self.press(ACTION)
        time.sleep(.8)
        self.press(BACK)
        return saved

    def save_supplies(self):
        self.go(250961, 584790, 380)
        self.turn(0)
        self.press(ACTION)
        time.sleep(2)
        self.press(ACTION)
        drink = self.wait(lambda s: s.items.get(HEALTH_DRINK) == 1)
        assert drink.collected & 16, drink
        print("health drink", drink, flush=True)

        self.go(250055, 583680, 360)
        self.turn(3072)
        self.press(ACTION)
        time.sleep(2)
        self.press(ACTION)
        supplies = self.wait(lambda s: s.items.get(FIRST_AID_KIT) == 1)
        assert supplies.items == {SILVER: 1, HEALTH_DRINK: 1, FIRST_AID_KIT: 1}, supplies
        assert supplies.collected & 48 == 48, supplies
        print("first aid kit", supplies, flush=True)

        self.go(251350, 576130, 270)
        self.turn(1024)
        saved = self.frame()
        self.press(ACTION)
        time.sleep(.4)
        self.press("s")  # Move from slot one to the empty slot.
        self.press(ACTION)
        self.press(ACTION)
        time.sleep(.4)
        self.press(BACK)
        return saved

    def load_notebook(self, saved):
        self.press(ACTION)
        restored = self.wait(lambda s: s.room == INFIRMARY and s.items == saved.items)
        assert restored == saved, (saved, restored)
        print("cold load restored the infirmary pose, latch, health and inventory", restored, flush=True)
        return restored

    def return_to_equipment(self, items):
        self.go(233472, 576150, 400)
        self.go(233472, 587366, 320)
        self.turn(0)
        self.door(SOUTH, (591462, 77004, 0), items)
        self.go(591462, 81920, 450)
        self.go(611123, 81920, 300)
        self.turn(1024)
        self.door(LANDING, (438271, 201113, 1024), items)
        self.go(443100, 201113, 430)
        self.go(443100, 188006, 430)
        self.turn(1024)
        for _ in range(8):
            upstairs = self.frame()
            if upstairs.room == EAST:
                break
            self.press("w", .65)
        else:
            raise AssertionError(("east stair ascent", upstairs))
        assert (upstairs.x, upstairs.z, upstairs.yaw) == (-192512, 174899, 3072), upstairs
        assert upstairs.items == items, upstairs
        time.sleep(1.1)
        print("ascended east stairs", upstairs, flush=True)
        self.go(-204800, 174900, 500)
        self.go(-204800, 292864, 650)
        self.go(-208896, 292864, 280)
        self.turn(3072)
        self.door(UPPER_NORTH, (-62668, 784384, 3072), items)
        self.go(-131481, 784384, 400)
        self.go(-131481, 789300, 260)
        self.turn(0)
        self.door(EQUIPMENT, (-403865, 398130, 0), items)

    def collect_chemical(self, items):
        # Walk around the south end of the equipment shelves.
        self.go(-403865, 401300, 270)
        self.go(-411700, 401300, 280)
        self.go(-411700, 411238, 290)
        self.go(-412058, 411238, 280)
        self.turn(3072)
        self.press(ACTION)
        time.sleep(2.7)
        self.press(ACTION)
        chemical = self.wait(lambda s: s.items.get(CHEMICAL) == 1)
        expected = items | {CHEMICAL: 1}
        assert chemical.items == expected and chemical.collected & 64, chemical
        print("chemical pickup", chemical, flush=True)
        self.go(-411700, 401300, 280)
        self.go(-403865, 401300, 270)
        self.go(-403865, 398130, 280)
        self.turn(2048)
        self.door(UPPER_NORTH, (-131481, 789299, 2048), expected)
        self.go(-118374, 789299, 260)
        self.turn(0)
        self.door(LAB, (-261324, 398130, 0), expected)
        return chemical.items

    def tap(self, x, y):
        event = KeyEvent(display=self.display, window=self.window, same=1,
                         x=x, y=30 + 192 + y, keycode=1)
        for kind in (4, 5):
            event.type = kind
            assert self.x11.XSendEvent(self.display, self.window, 0, 1 << (kind - 2), C.byref(event))
            self.x11.XFlush(self.display)
            time.sleep(.18)

    def collect_gold(self, items):
        self.go(-260700, 404250, 480)
        self.go(-242483, 404950, 275)
        self.turn(0)
        geometry = sp.check_output(["xwininfo", "-id", hex(self.window)], text=True)
        if not re.search(r"Width: 256\s+Height: 414\b", geometry):
            raise RuntimeError("Set melonDS to stacked 1x screens with a visible menu bar")
        self.tap(42, 179)   # Inventory
        self.tap(42, 35 + 8*list(items).index(CHEMICAL))
        self.tap(112, 147)  # Examine
        self.tap(32, 147)   # Use
        self.wait(lambda s: (s.x, s.z, s.yaw) == (-242483, 405094, 0))
        time.sleep(10.8)
        self.press(ACTION)
        time.sleep(2.7)
        self.press(ACTION)
        gold = self.wait(lambda s: s.items.get(GOLD) == 1)
        assert gold.items == (items | {GOLD: 1}) and gold.collected & 256, gold
        print("gold pickup after using the Chemical by touch", gold, flush=True)

    def verify_record(self, state, slot=1):
        record = self.mtools("mtype", f"::/sh1dsi/note{slot:02d}a.sav", capture_output=True).stdout
        magic, version, size, generation = struct.unpack_from("<4sHHI", record)
        assert (magic, version, size, generation, len(record)) == (b"SHGS", 5, 508, 1, 524)
        x, z, ticks, saves, health = struct.unpack_from("<iiIIi", record, 12)
        yaw, flags, room = struct.unpack_from("<HHB", record, 244)
        assert (x, z, yaw, room, health) == (state.x, state.z, state.yaw, state.room, state.health)
        expected = 15 | state.collected
        assert ticks > 0 and saves == slot and flags & expected == expected, (ticks, saves, flags)
        print("production save written", ticks, "simulation ticks", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("nds", "elf", "data", "emulator", "config", "mtools", "scratch"):
        parser.add_argument("--" + name, type=lambda p: Path(p).resolve(), required=True)
    parser.add_argument("--nm", default="arm-none-eabi-nm")
    parser.add_argument("--storage", choices=("dldi", "sd"), default="dldi")
    parser.add_argument("--through-gold", action="store_true",
                        help="continue through the chemistry puzzle after cold load")
    parser.add_argument("--with-supplies", action="store_true",
                        help="collect the infirmary medicine and cold-load a second notebook")
    parser.add_argument("--through-courtyard", action="store_true",
                        help="place both medallions and return to South Hall after the chemistry puzzle")
    parser.add_argument("--through-otherworld", action="store_true",
                        help="continue through the courtyard, boiler and tower to the Otherworld")
    args = parser.parse_args()
    courtyard = args.through_courtyard or args.through_otherworld
    if courtyard and sys.platform != "linux":
        parser.error("the courtyard and Otherworld routes use live ARM9 RAM reads on Linux")
    worktree = Path(__file__).resolve().parents[1]
    if args.scratch.is_relative_to(worktree) and not args.scratch.is_relative_to(worktree / "tmp"):
        parser.error("use a private scratch directory outside tracked source")
    args.scratch.mkdir(parents=True, exist_ok=True)
    directory = Path(tempfile.mkdtemp(prefix="school-", dir=args.scratch))
    print(directory, flush=True)
    replay = Replay(args, directory)
    with replay:
        replay.solve_piano()
        replay.visit_infirmary()
        saved = replay.save_infirmary()
    replay.verify_record(saved)
    if args.with_supplies:
        with replay:
            replay.load_notebook(saved)
            saved = replay.save_supplies()
        replay.verify_record(saved, slot=2)
    with replay:
        restored = replay.load_notebook(saved)
        if args.through_gold or courtyard:
            replay.return_to_equipment(restored.items)
            items = replay.collect_chemical(restored.items)
            replay.collect_gold(items)
            if courtyard:
                from school_courtyard import complete_courtyard
                items |= {GOLD: 1}
                complete_courtyard(replay, items)
                if args.through_otherworld:
                    from school_tower import complete_tower
                    complete_tower(replay, items)


if __name__ == "__main__":
    main()
