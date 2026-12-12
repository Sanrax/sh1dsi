"""Power the boiler and enter the Otherworld after both medallions are placed."""

from pathlib import Path
import time

from school_courtyard import COURTYARD, CourtyardControls, MOON_PLACED, SUN_PLACED, wait_until
from school_replay import ACTION, LANDING, SOUTH

BASEMENT, BOILER = 3, 2
CLOCK, FAR_CLOCK, PASSAGE, OTHERWORLD = 20, 21, 22, 24


class TowerControls(CourtyardControls):
    formats = CourtyardControls.formats | {"powered": "B"}


def visit_boiler(replay, controls, items):
    controls.move(573440, 81920, 420, SOUTH)
    controls.move(611123, 81920, 300, SOUTH)
    controls.turn(1024, 44)
    replay.door(LANDING, (438271, 201113, 1024), items)
    replay.go(443100, 201113, 390)
    replay.go(443100, 174489, 420)
    replay.turn(1024)
    replay.press("w", 3)
    basement = replay.wait(lambda frame: frame.room == BASEMENT)
    assert (basement.x, basement.z, basement.yaw) == (237568, -77824, 3072), basement
    print("descended to the basement", basement, flush=True)
    time.sleep(.8)
    replay.go(231300, -77824, 500)
    replay.go(231300, -70451, 520)
    replay.go(221183, -70451, 380)
    replay.turn(3072)
    replay.door(BOILER, (91750, -79872, 3072), items)
    replay.go(91750, -71680, 370)
    replay.go(86016, -71680, 330)
    replay.turn(3072)
    assert not controls.read("powered")
    replay.press(ACTION)
    time.sleep(1)
    replay.press(ACTION)
    assert wait_until(lambda: controls.read("powered"), 7.5), replay.frame()
    time.sleep(2.2)
    print("powered the boiler", replay.frame(), flush=True)
    replay.go(91750, -71680, 370)
    replay.go(91750, -79872, 350)
    replay.turn(1024)
    replay.door(BASEMENT, (221183, -70451, 1024), items)
    replay.go(231300, -70451, 520)
    replay.go(231300, -77824, 470)
    replay.turn(1024)
    replay.press("w", 3)
    upstairs = replay.wait(lambda frame: frame.room == LANDING)
    assert (upstairs.x, upstairs.z, upstairs.yaw) == (454656, 174489, 3072), upstairs
    replay.go(442900, 174489, 420)
    replay.go(442900, 201113, 420)
    replay.go(438200, 201113, 290)
    replay.turn(3072)
    replay.door(SOUTH, (611123, 81920, 3072), items)


def enter_otherworld(replay, controls, items):
    replay.go(573440, 81920, 420)
    replay.go(573440, 93400, 275)
    replay.turn(0)
    replay.door(COURTYARD, (-80691, -280576, 0), items)
    controls.move(-75059, -278528, 490)
    controls.move(-63320, -275875, 570)
    controls.move(-55892, -278132, 480)
    controls.move(-54744, -278671, 445)
    controls.turn(1536, 50)
    replay.door(CLOCK, (-409600, -244121, 2048), items)
    replay.go(-409600, -247398, 350)
    replay.turn(2048)
    replay.press(ACTION)
    passage = replay.wait(lambda frame: frame.room == PASSAGE)
    assert passage.items == items, passage
    time.sleep(4)
    replay.go(-245760, -230950, 420)
    replay.turn(0)
    replay.press(ACTION)
    far_tower = replay.wait(lambda frame: frame.room == FAR_CLOCK, timeout=14)
    assert far_tower.items == items, far_tower
    time.sleep(1)
    replay.go(-573440, -247398, 400)
    replay.turn(2048)
    replay.press(ACTION)
    arrival = replay.wait(lambda frame: frame.room == OTHERWORLD)
    assert (arrival.x, arrival.z, arrival.yaw) == (-54556, -278859, 3584), arrival
    assert arrival.items == items and arrival.health > 0, arrival
    assert controls.read("placed") == SUN_PLACED | MOON_PLACED and controls.read("powered"), arrival
    print("entered the Otherworld after the boiler and tower passage", arrival, flush=True)


def complete_tower(replay, items):
    assert replay.frame().room == SOUTH
    with Path(f"/proc/{replay.proc.pid}/mem").open("rb", buffering=0) as memory:
        controls = TowerControls(replay, memory.fileno())
        visit_boiler(replay, controls, items)
        enter_otherworld(replay, controls, items)
