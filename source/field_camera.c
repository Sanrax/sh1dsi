#include <stdlib.h>
#include "field_camera.h"
#include "field_event.h"
#include "cinematic.h"
#include "particles.h"
#include "player.h"
#include "statue.h"

static CameraPose renderedView, mapView;
static int mapProjection;

// Spatial sound and the next handoff use the last rendered world pose.
const CameraPose *playerView(void) { return &renderedView; }

void playerSetMapCamera(const CameraPose *view, int projection)
{
    mapProjection = view ? projection : 0;
    if (view) mapView = *view;
}

static CameraVector upright(const CameraPose *view)
{
    int dx = view->watchX - view->x, dz = view->watchZ - view->z;
    int vertical = view->watchY - view->y;
    int horizontal = abs(dx) > abs(dz) ? abs(dx) : abs(dz);
    if (abs(vertical)/16 <= horizontal) return (CameraVector){0, 4096, 0};
    // A near-vertical forward vector loses precision in the cross
    // product with world up. Its horizontal projection keeps the roll.
    int sign = vertical > 0 ? 4096 : -4096;
    return horizontal ? (CameraVector){(int64_t)sign*dx/horizontal, 0, -(int64_t)sign*dz/horizontal}
                      : (CameraVector){0, 0, 4096};
}

FieldCamera fieldCameraResolve(const Medallion *medal, RoomOrigin origin)
{
    FieldCamera frame = {.nearPlane = playerDoorCameraActive() ? 512 : 1024};
    if (!playerReady() || (medal->phase != MedalHanging && medal->phase != MedalFinished)) {
        // The two MAP1_S01 medallion shots are already in DS room units.
        frame.pose = medal->phase >= MedalLanded ? (CameraPose){-2846,5345,-4362,3276,286,-6348}
                                                : (CameraPose){5529,4853,-4034,-757,4505,-9277};
        frame.up.y = 4096;
        frame.projection = medal->phase == MedalHanging ? 353 : medal->projection;
    } else {
        frame.projection = (roomFeatures(roomCurrent()) & RoomFeatureArena) ?
                           playerCameraEventProjection() : 224;
        CameraPose view;
        if (!fieldEventCamera(&view, &frame.projection)) {
            if (mapProjection) {
                view = mapView;
                frame.projection = mapProjection;
            } else if (statueView(&view)) frame.projection = 376;
            else view = playerAutomaticCamera(&frame.up);
        }
        if (!(frame.up.x | frame.up.y | frame.up.z)) frame.up = upright(&view);
        renderedView = view;
        particlesCamera(&view);
        frame.pose = (CameraPose){(view.x-origin.x)/2, -view.y/2, (origin.z-view.z)/2,
                                 (view.watchX-origin.x)/2, -view.watchY/2, (origin.z-view.watchZ)/2};
    }
    // Event_ScreenFadeCmd type 2 can adjust the lens independently of
    // the pose, including on the way back to an automatic road.
    if (cinematicBorderZoom()) frame.projection = cameraEventProjection(cinematicBorderShade());
    return frame;
}
