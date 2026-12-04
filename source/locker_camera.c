// SPDX-License-Identifier: GPL-3.0-only
// MAP1_S03 Map_WorldObjectsUpdate camera commands for the locker aisle.
// Copyright (C) 2026 shdecompilations
#include "game_state.h"
#include "locker_camera.h"

CameraOverride lockerCameraOverride(LockerCameraState *state, int x, int z, unsigned flags)
{
    if ((flags & (CatLockerOpened | LockerBodyFell)) == CatLockerOpened) {
        *state = LockerCameraIdle;
        return (CameraOverride){{-248340, -16957, 71352, -245760, 0, z > 75776 ? z : 75776},
                                .active = true, .warpEye = true};
    }
    if (x >= -235520 || z >= 88473) {
        bool warp = *state != LockerCameraIdle;
        *state = LockerCameraIdle;
        return (CameraOverride){.warpEye = warp};
    }
    if (!(flags & CatLockerOpened)) {
        if (x <= -245760) {
            *state = LockerCameraFixed;
            return (CameraOverride){{-239534, -7700, 91340, -249364, -5038, 78479},
                                    .active = true, .warpEye = true, .warpWatch = true};
        }
        bool warp = *state != LockerCameraFollowing;
        *state = LockerCameraFollowing;
        return (CameraOverride){{-250593, -12288, z+2007, -239534, -1269, z-2949},
                                .active = true, .warpEye = warp, .warpWatch = warp};
    }
    if (z <= 76185) {
        *state = LockerCameraIdle;
        return (CameraOverride){{-246374, -13516, 84049, -245678, -3481, 71106},
                                .active = true, .warpEye = true, .warpWatch = true};
    }
    bool warp = *state == LockerCameraIdle;
    *state = LockerCameraFollowing;
    return (CameraOverride){{-246865, -1679, z-9216, -244736, -4464, z+6758},
                            .active = true, .warpEye = warp, .warpWatch = warp};
}
