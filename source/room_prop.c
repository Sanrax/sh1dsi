#include "room_prop.h"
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

const PropGlow *roomPropGlow(unsigned state)
{
    // MAP1_S00 Map_WorldObjectsUpdate, effect 31 at (20.58, -1.14, -17.41).
    static const PropGlow indicator = {5268, -292, -4457, 901, false};
    return state == BoilerReadyBatch ? &indicator : NULL;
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

static int hingeAngle(unsigned state)
{
    switch (state) {
    case LockerLeavesBatch: return lockerAngle();
    case LockerBodyDoorBatch: return lockerBodyDoorAngle();
    case BoilerNorthLeaf: case BoilerSouthLeaf: return boilerGateAngle(state-BoilerNorthLeaf);
    case ShotgunStallBatch: return shotgunStallAngle();
    default: return 0;
    }
}

bool roomPropPose(unsigned state, const Medallion *medal, RoomOrigin origin, int scale, PropPose *pose)
{
    // The loader owns the pivot. Update only the live part of the pose.
    pose->angle = 0;
    pose->shift[0] = pose->shift[1] = pose->shift[2] = 0;
    if (state >= FieldPickupBatch && state < FieldPickupEnd) return pickupFieldVisible(state-FieldPickupBatch);
    switch (state) {
    case CafeInsideBatch: return !cafeExterior();
    case CafeIntactBatch: return !cafeExterior() && !cafeBroken();
    case CafeBrokenBatch: return cafeBroken();
    case CafeOutsideBatch: return cafeExterior();
    case StaticBatch: return true;
    case HangingSilverBatch:
        if (medal->phase >= MedalLanded) return false;
        if (medal->phase >= MedalSwing) {
            pose->axis = PropX;
            pose->angle = medal->angle*8;
            pose->shift[1] = -medal->y/(2*scale)-pose->pivot[1];
            pose->shift[2] = (origin.z-medal->z)/(2*scale)-pose->pivot[2];
        }
        break;
    case FallenSilverBatch: return medal->phase >= MedalLanded && !pickupHidden(SilverHeld);
    case DrinkBatch: return !pickupHidden(DrinkHeld);
    case KitBatch: return !pickupHidden(KitHeld);
    case ChemicalBatch: return !pickupHidden(ChemicalTaken);
    case IntactHandBatch: return !statueOpened();
    case OpenHandBatch: return statueOpened();
    case GoldAtHandBatch: return statueOpened() && !pickupHidden(GoldHeld);
    case BoilerUnwiredBatch: return arenaCleared() || !(towerFlags() & MoonPlaced);
    case BoilerReadyBatch: return !arenaCleared() && (towerFlags() & MoonPlaced);
    case BoilerGlowBatch: return !arenaCleared() && boilerGlow();
    case LobbyKitBatch: return !pickupHidden(LobbyKitHeld);
    case LobbyBulletsBatch: return !pickupHidden(LobbyBulletsHeld);
    case LobbyNearFanBatch: case LobbyFarFanBatch:
        pose->axis = PropZ;
        pose->angle = fanAngle[state-LobbyNearFanBatch]*8;
        break;
    case PictureCardBatch: return !pickupHidden(PictureCardHeld);
    case PhoneDeskBatch: return phoneDeskVisible();
    case RubberBallBatch: return !pickupHidden(RubberBallHeld);
    case RoofBallBatch: return (roofDrainFlags() & RoofBallPlugged) != 0;
    case RoofValveBatch:
        pose->axis = PropX;
        pose->angle = roofValveAngle()*8;
        break;
    case ClassroomKeyBatch: return !pickupHidden(ClassroomKeyTaken);
    case LockerLeavesBatch: case LockerBodyDoorBatch: case BoilerNorthLeaf:
    case BoilerSouthLeaf: case ShotgunStallBatch:
        pose->axis = PropY;
        pose->angle = -hingeAngle(state)*8;
        break;
    case LockerContentsBatch: return lockerAngle() <= -65;
    case LockerBodyContentsBatch: return lockerBodyActive() || (lockerFlags() & LockerBodyFell);
    case LibraryReserveKeyBatch: return !pickupHidden(LibraryReserveKeyTaken);
    case BasementAmpouleBatch: return !pickupHidden(BasementAmpouleTaken);
    case BasementShellsBatch: return !pickupHidden(BasementShellsTaken);
    case BasementSpareShellsBatch: return !pickupHidden(BasementSpareShellsTaken);
    case RestroomShotgunBatch: return !pickupHidden(ShotgunTaken);
    case BoilerLiftBatch:
        if (arenaLiftActive()) pose->shift[1] = -arenaLiftDepth()/(2*scale);
        break;
    case ArenaSphereBatch: case ArenaWheelBatch:
        pose->axis = PropY;
        pose->angle = -arenaPropAngle(state == ArenaSphereBatch);
        break;
    case GordonKeyBatch: return !pickupHidden(GordonKeyTaken);
    case FlaurosBatch: return !pickupHidden(FlaurosTaken);
    case DrawbridgeKeyBatch: return !pickupHidden(DrawbridgeKeyTaken);
    case WheelchairBatch:
        pose->axis = PropZ;
        pose->angle = wheelAngle*8;
        pose->pitch = -489*8;
        pose->yaw = 1308*8;
        break;
    case DrawbridgeSpanBatch:
        pose->axis = PropZ;
        pose->angle = -drawbridgeAngle()*8;
        break;
    default: return false;
    }
    return true;
}
