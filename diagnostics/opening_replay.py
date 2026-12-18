"""New Game segments for school_replay.py. Only send game inputs and read ARM9 state."""
import time

ROOMS = {"sighting": 78, "first_gate": 78, "alley": 79, "second_gate": 79, "match": 81, "corpse": 82, "wake": 83}
FORMATS = {"actorCount": "I", "roadIndex": "i", "playback": "2I", "cherylX": "i", "sceneLevel": "i", "magazines": "4I"}


def run_until(r, predicate, timeout):
    codes = [r.x11.XKeysymToKeycode(r.display, ord(key)) for key in "/w"]
    try:
        for code in codes:
            assert r.xtest.XTestFakeKeyEvent(r.display, code, 1, 0)
        r.x11.XFlush(r.display)
        r.wait(predicate, timeout)
    finally:
        for code in reversed(codes):
            assert r.xtest.XTestFakeKeyEvent(r.display, code, 0, 0)
        r.x11.XFlush(r.display)
    time.sleep(.45)


def play(r, name):
    def active(_):
        return r.read("playback")[0] != 0

    def finished(f):
        return not active(f)

    if name == "sighting":
        r.skip_boot()
        time.sleep(.65)
        r.action()
        time.sleep(.25)
        r.action()
        r.wait(lambda f: f.room == 78 and f.health)
        time.sleep(1)
        r.press("Return")
        r.wait(active)
        r.press("Return")
        r.wait(finished)
        time.sleep(.5)
        run_until(r, active, 6)
        r.wait(finished, 20)
        time.sleep(.7)
        r.press("Return")
        r.wait(active, 12)
        r.wait(finished, 26)
        r.assert_state(78, (-29*4096, 125*4096, 2560))
    elif name == "first_gate":
        r.turn(3072)
        run_until(r, active, 14)
        r.wait(finished, 10)
        time.sleep(.3)
        r.turn(2048)
        run_until(r, lambda f: f.z <= 48.2*4096, 22)
        assert r.read("cherylX")[0] > -58*4096
        r.turn(1024)
        run_until(r, lambda f: f.x >= -57.4*4096, 5)
    elif name == "alley":
        r.action()
        r.wait_room(79)
        time.sleep(1.4)
        r.assert_state(79, (-396492+1638, 247*4096, 1024))
    elif name == "second_gate":
        r.turn(1110)
        run_until(r, lambda f: f.x >= -92*4096, 4)
        r.turn(2048)
        run_until(r, lambda f: f.z <= 230.5*4096, 9)
        r.turn(3072)
        run_until(r, lambda f: f.x <= -109.3*4096, 8)
        r.turn(2048)
        run_until(r, lambda f: f.z <= 224.65*4096, 4)
        assert r.read("sceneLevel")[0] == 1920
    elif name == "match":
        r.action()
        r.wait_room(81)
        time.sleep(1.4)
        r.assert_state(81, (-270*4096, 256*4096-1638, 2048))
        run_until(r, active, 3)
        r.wait(lambda f: 155 <= r.read("playback")[1] < 215)
        assert r.read("sceneLevel")[0] == 3840
        r.wait(lambda f: 225 <= r.read("playback")[1] < 246)
        assert 0 < r.read("sceneLevel")[0] < 3840
        r.wait(finished)
        assert r.read("sceneLevel")[0] == 3840
    elif name == "corpse":
        for yaw, target in ((2048, 254.4), (1024, -267.55), (2048, 245.35),
                            (1024, -259.8), (2048, 229.3), (1024, -252.5)):
            r.turn(yaw)
            if yaw == 2048:
                run_until(r, lambda f: f.z <= target*4096, 7)
            else:
                run_until(r, lambda f: f.x >= target*4096, 5)
        assert r.read("actorCount") == (0,)
        r.turn(2048)
        run_until(r, active, 5)
        r.wait(finished, 12)
        r.wait_room(82)
        time.sleep(.4)
        r.assert_state(82, (-1028587, 895221, 1280))
        assert r.read("actorCount") == (3,)
    elif name == "wake":
        r.wait(lambda f: f.room == 82 and 0 < f.health < 100*4096, 20)
        r.wait(lambda f: f.room == 82 and not f.health, 25)
        r.wait_room(83, 12)
        r.wait(lambda f: f.health == 100*4096 and not r.read("actorCount")[0])
        time.sleep(1.1)
        r.press("Return")
        r.wait(lambda f: active(f) and r.read("playback")[1] >= 50, 10)
        r.assert_state(83, (8400, 1111648, 1024), items={})
        r.press("Return")
        r.wait(finished)
        time.sleep(.5)
        r.assert_state(83, (7824, 1106176, 2162), items={160: 1})
        assert r.read("magazines") == (15, 0, 0, 0)
        assert r.read("roadIndex") == (74,)
        return
    else:
        raise ValueError(name)
    r.assert_state(ROOMS[name], items={})
