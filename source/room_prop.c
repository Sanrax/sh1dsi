#include "room_prop.h"
#include "room_contract.h"
#include "arena.h"
#include "cafe.h"
#include "boiler_gate.h"
#include "drawbridge.h"
#include "game_state.h"
#include "inspection.h"
#include "locker_body.h"
#include "phone.h"
#include "pickup.h"
#include "shotgun_stall.h"
#include "statue.h"
#include "valve.h"

static unsigned fanAngle[2], wheelAngle;

const PropGlow *roomPropGlow(unsigned kind)
{
    // MAP1_S00 Map_WorldObjectsUpdate, effect 31 at (20.58, -1.14, -17.41).
    static const PropGlow indicator = {5268, -292, -4457, 901, false};
    return kind == PropBoilerReady ? &indicator : NULL;
}

void roomPropTick(void)
{
    static uint32_t rng;
    // MAP0_S00 Map_WorldObjectsUpdate varies the angular velocity.
    rng = rng*1664525u + 1013904223u;
    unsigned wheelSpeed = 1024 + ((rng >> 17) & 511);
    wheelAngle = (wheelAngle + ((wheelSpeed*136) >> 12)) & 4095;
    // The two MAP1_S02 fans vary their angular speeds independently.
    for (unsigned fan = 0; fan < 2; fan++) {
        rng = rng*1664525u + 1013904223u;
        unsigned speed = (fan ? 2332 : 2048) + ((rng >> 17) & 511);
        // Rotation about Z changes sign in the DS room basis.
        fanAngle[fan] = (fanAngle[fan] + ((speed*136) >> 12)) & 4095;
    }
}

static int hingeAngle(unsigned kind, unsigned argument)
{
    switch (kind) {
    case PropLockerLeaves: return lockerAngle();
    case PropLockerBodyDoor: return lockerBodyDoorAngle();
    case PropBoilerLeaf: return boilerGateAngle(argument);
    case PropShotgunStall: return shotgunStallAngle();
    default: return 0;
    }
}

bool roomPropPose(unsigned kind, unsigned argument, const Medallion *medal, RoomOrigin origin, int scale, PropPose *pose)
{
    // The loader owns the pivot. Update only the live part of the pose.
    pose->angle = 0;
    pose->shift[0] = pose->shift[1] = pose->shift[2] = 0;
    switch (kind) {
    case PropCafeInside: return !cafeExterior();
    case PropCafeIntact: return !cafeExterior() && !cafeBroken();
    case PropCafeBroken: return cafeBroken();
    case PropCafeOutside: return cafeExterior();
    case PropUntilEvent: return !gameEvent(&activeGame, argument);
    case PropPickup: return pickupFieldVisible(argument);
    case PropStatic: return true;
    case PropHangingSilver:
        if (medal->phase >= MedalLanded) return false;
        if (medal->phase >= MedalSwing) {
            pose->axis = PropX;
            pose->angle = medal->angle*8;
            pose->shift[1] = -medal->y/(2*scale)-pose->pivot[1];
            pose->shift[2] = (origin.z-medal->z)/(2*scale)-pose->pivot[2];
        }
        break;
    case PropFallenSilver: return medal->phase >= MedalLanded && pickupFieldVisible(0);
    case PropIntactHand: return !statueOpened();
    case PropOpenHand: return statueOpened();
    case PropGoldAtHand: return statueOpened() && pickupFieldVisible(0);
    case PropBoilerUnwired: return arenaCleared() || !(towerFlags() & MoonPlaced);
    case PropBoilerReady: return !arenaCleared() && (towerFlags() & MoonPlaced);
    case PropBoilerGlow: return !arenaCleared() && boilerGlow();
    case PropFan:
        pose->axis = PropZ;
        pose->angle = fanAngle[argument]*8;
        break;
    case PropPhoneDesk: return phoneDeskVisible();
    case PropRoofBall: return (roofDrainFlags() & RoofBallPlugged) != 0;
    case PropRoofValve:
        pose->axis = PropX;
        pose->angle = roofValveAngle()*8;
        break;
    case PropLockerLeaves: case PropLockerBodyDoor: case PropBoilerLeaf: case PropShotgunStall:
        pose->axis = PropY;
        pose->angle = -hingeAngle(kind, argument)*8;
        break;
    case PropLockerContents: return lockerAngle() <= -65;
    case PropLockerBodyContents: return lockerBodyActive() || (lockerFlags() & LockerBodyFell);
    case PropBoilerLift:
        if (arenaLiftActive()) pose->shift[1] = -arenaLiftDepth()/(2*scale);
        break;
    case PropArenaRotor:
        pose->axis = PropY;
        pose->angle = -arenaPropAngle(argument == 0);
        break;
    case PropWheelchair:
        pose->axis = PropZ;
        pose->angle = wheelAngle*8;
        pose->pitch = -489*8;
        pose->yaw = 1308*8;
        break;
    case PropDrawbridgeSpan:
        pose->axis = PropZ;
        pose->angle = -drawbridgeAngle()*8;
        break;
    default: return false;
    }
    return true;
}
