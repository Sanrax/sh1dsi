#include <assert.h>
#include <stdio.h>
#include "camera.h"
#include "firearm.h"
enum { KEY_X = 1024, KEY_SELECT = 4, KEY_L = 512, KEY_R = 256 };
#include "field_controls.h"

int main(void)
{
    for (int i = 0; i < ControllerPresets; i++) {
        Settings settings = {.controller = i};
        for (unsigned mask = 0; mask < 4096; mask++)
            assert(fieldKeys(fieldKeys(mask, &settings), &settings) == mask);
        assert(fieldKeys(KEY_X, &settings) == (i == 2 ? KEY_SELECT : KEY_X));
        assert(fieldKeys(KEY_R, &settings) == (i == 1 ? KEY_L : KEY_R));
    }
    assert(firearmReadyInput(true, false, true, true));
    assert(!firearmReadyInput(true, false, false, false));
    assert(firearmReadyInput(true, true, true, true));
    assert(firearmReadyInput(true, true, false, false));
    assert(!firearmReadyInput(true, true, true, true));
    assert(firearmReadyInput(true, true, true, true));
    firearmInterrupt();
    assert(!firearmReadyInput(true, true, true, false));
    assert(firearmReadyInput(true, true, true, true));
    assert(!firearmReadyInput(false, true, true, false));
    assert(!firearmReadyInput(true, true, false, false));
    CameraRoad road = {0};
    CameraSubject subject = {0};
    CameraAim aim = {0};
    CameraHead head = {.position={0,-7200,0}, .rotation={{4096,0,0},{0,4096,0},{0,0,4096}}};
    CameraVector eye = cameraSelfView(&aim, &road, &subject, &head, NULL, 136);
    assert(eye.y == -6914 && eye.x > 460 && eye.x < 485 && eye.z < -550 && eye.z > -580);
    for (unsigned i = 0; i < 4096; i++) {
        CameraFocus focus = {i*5,-3100};
        head.heading = i;
        CameraVector p = cameraSelfView(&aim, &road, &subject, &head, &focus, 137);
        assert(p.x*p.x+p.z*p.z < 740*740 && aim.active);
    }
    puts("Verified three DSi layouts, ready latch and Self View.");
}
