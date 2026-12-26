// MAP1_S02 courtyard event, timing checked against the NTSC-U intro.
#include <nds.h>
#include "cinematic.h"
#include "otherworld.h"
#include "otherworld_camera.h"

enum { DescendRamp = 785, StopWalking = 1139, IntroEnd = 1611 };
static OtherworldCamera introCamera;
static const Cinematic intro;

bool otherworldStartIntro(SceneOpen open)
{
    if (!cinematicStart(&intro, open)) return false;
    otherworldCameraStart(&introCamera);
    return true;
}

bool otherworldIntroActive(void) { return cinematicPlaying(&intro); }

void otherworldDrawDrainWater(unsigned texture, unsigned palette, unsigned fog, unsigned frame)
{
    // MAP1_S02 runs two short streams in opposite directions along the gutter.
    RoomOrigin origin = roomOrigin();
    const int y = -410/2, z = (origin.z+209715)/2;
    const int minX = (-67174-origin.x)/2, maxX = (-60620-origin.x)/2;
    GFX_TEX_FORMAT = texture;
    GFX_PAL_FORMAT = palette;
    glColor(RGB15(31,31,31));
    for (unsigned i = 0; i < 10; i++) {
        int along = (frame*7 + i*2089)%6554;
        int tail = along > 2048 ? along-2048 : 0;
        int x = i & 1 ? maxX-along/2 : minX+along/2;
        int tx = i & 1 ? maxX-tail/2 : minX+tail/2;
        int fade = along < 1024 ? along : along > 5530 ? 6554-along : 1024;
        int u = i%3 ? 32 : 0, v = i%3 == 2 ? 64 : 0;
        glPolyFmt(POLY_ALPHA(1+fade/128) | POLY_CULL_NONE | POLY_ID(16+i) | fog);
        glBegin(GL_QUADS);
        glTexCoord2t16(u*16,v*16);
        glVertex3v16(x,y,z-409);
        glTexCoord2t16((u+31)*16,v*16);
        glVertex3v16(x,y,z+409);
        glTexCoord2t16((u+31)*16,(v+63)*16);
        glVertex3v16(tx,y,z+409);
        glTexCoord2t16(u*16,(v+63)*16);
        glVertex3v16(tx,y,z-409);
        glEnd();
    }
}

static int lerp(int from, int to, int time, int duration)
{
    if (time >= duration) return to;
    return from + (to-from)*time/duration;
}

static void finish(bool skipped)
{
    playerFinishOtherworld(skipped ? NULL : &introCamera.motion);
}

static bool advance(unsigned introAge)
{
    // The camera pan starts on the third VBlank of the walking cue.
    // Most USA 1.1 manual camera updates span three VBlanks here.
    if (introAge >= DescendRamp && (introAge-DescendRamp+1)%3 == 0)
        otherworldCameraAdvance(&introCamera, 4096/20);
    PlayerAction action = PlayerMove;
    if (introAge >= DescendRamp && introAge < StopWalking) {
        // State 53 walks toward the authored (-18.18, -62.24) waypoint.
        // Sample the acceleration, the ramp exit, and the steady walk.
        static const SceneWaypoint path[] = {
            {DescendRamp, -54556, -278859}, {795, -54635, -278766},
            {810, -55420, -277829}, {855, -57663, -275144},
            {StopWalking, -74458, -254955}
        };
        int x, z;
        cinematicPosition(path, sizeof path/sizeof *path, introAge, &x, &z);
        int yaw = introAge >= StopWalking-8 ? lerp(3644, 3584, introAge-StopWalking+8, 8) :
                                             lerp(3584, 3644, introAge-DescendRamp, 10);
        playerScriptedPose(x, z, yaw);
        action = PlayerScriptedWalk;
    } else if (introAge >= 299 && introAge < DescendRamp) {
        action = PlayerGesture;
    } else if (introAge == StopWalking) {
        playerScriptedPose(-74458, -254955, 3584);
    }
    return playerTick(0, 0, action);
}

static CameraPose view(void)
{
    return cameraAimView(introCamera.motion.eye, &introCamera.motion.aim);
}

static int projection(void)
{
    return lerp(224, 376, cinematicAge(), 71);
}

static const SceneCue cues[] = {
    {226, 299, 226}, {664, DescendRamp, 664}, {1315, 1543, 1315}
};
static const Cinematic intro = {
    .border = BorderFade,
    .asset = "courtyardintro", .cues = cues, .count = sizeof cues/sizeof *cues,
    .duration = IntroEnd, .skipFrom = 8, .skipUntil = 1543, .reveal = 45,
    .advance = advance, .view = view, .projection = projection, .finish = finish
};
