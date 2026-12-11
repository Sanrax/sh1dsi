#ifndef SH1_ROOM_H
#define SH1_ROOM_H
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "medallion.h"

typedef enum { BridgeControl = 57, BalkanChurch = 56, GordonHouse = 55, GordonYard = 54, SchoolStreet = 53, SchoolLobby = 52, SplitHeadArena = 51, OtherworldMensRestroom = 50, OtherworldBoilerRoom = 49, OtherworldBasementStorage = 48,
               OtherworldBasementStair = 47, OtherworldEastLanding = 46,
               OtherworldEastClassroomNorth = 45, OtherworldEastClassroomSouth = 44,
               OtherworldLibrary = 43, OtherworldLibraryReserve = 42,
               OtherworldWestClassroomNorth = 41, OtherworldWestClassroomSouth = 40,
               MusicRoom = 39, OtherworldLockerRoom = 38, OtherworldUpperEastHall = 37, SchoolRooftop = 36,
               EquipmentRoom = 35, ChemistryLab = 34, UpperNorthHall = 33, SchoolCorridor = 32,
               EastCorridor = 31, SouthClassroom = 30, NorthClassroom = 29, OtherworldEastHall = 28, OtherworldSideHall = 27, OtherworldLobby = 26,
               OtherworldNorthHall = 25, OtherworldCourtyard = 24, Courtyard = 23,
               TowerPassage = 22, FarClockTower = 21, ClockTower = 20,
               FirstFloor = 12, OtherworldSouthHall = 11, SouthHall = 13, NorthHall = 16, OtherworldWestHall = 10, OtherworldReception = 8, Infirmary = 9,
               OtherworldRestroom = 14, OtherworldUpperRestroom = 15, OtherworldUpperWestHall = 17, RoofStairs = 18, OtherworldStorage = 19,
               TeachersSouth = 6, TeachersNorth = 7, OtherworldUpperNorthHall = 4, OtherworldUpperSouthHall = 5, BasementStair = 3, BoilerRoom = 2 } SchoolRoom;

// USA 1.1 overlay IDs. A room may use a different overlay after Split Head.
typedef enum { MapNoOverlay, MapSchoolGround = 3, MapSchoolUpper, MapOtherworldGround,
               MapOtherworldUpper, MapSchoolBoss = 8, MapSchoolRestored, MapOldTown,
               MapChurch, MapOverlayCount } MapOverlay;
const char *roomAssetName(SchoolRoom room);
const char *roomEnemyAsset(SchoolRoom room);
MapOverlay roomOverlay(SchoolRoom room);
int mapRunSpeed(MapOverlay map, int x, int z);

static inline bool roomIsOldTown(SchoolRoom room)
{
    return room == SchoolStreet || room == GordonYard || room == GordonHouse || room == BridgeControl;
}

static inline bool roomUsesSector(SchoolRoom room)
{
    return roomIsOldTown(room) || room == BalkanChurch;
}

static inline bool roomIsClassroom(SchoolRoom room)
{
    return room == NorthClassroom || room == SouthClassroom ||
           room == OtherworldWestClassroomNorth || room == OtherworldWestClassroomSouth ||
           room == OtherworldEastClassroomNorth || room == OtherworldEastClassroomSouth;
}

static inline bool roomIsTeachersRoom(SchoolRoom room)
{
    return room == TeachersSouth || room == TeachersNorth;
}

static inline bool roomIsRestroom(SchoolRoom room)
{
    return room == OtherworldRestroom || room == OtherworldUpperRestroom;
}

static inline bool roomUsesCardDoor(SchoolRoom from, SchoolRoom to)
{
    return (from == OtherworldReception && to == OtherworldWestHall) ||
           (from == OtherworldWestHall && to == OtherworldReception);
}

static inline bool roomUsesWestLatch(SchoolRoom from, SchoolRoom to)
{
    return (from == OtherworldWestHall && to == OtherworldNorthHall) ||
           (from == OtherworldNorthHall && to == OtherworldWestHall);
}

static inline bool roomIsLibrary(SchoolRoom room)
{
    return room == OtherworldLibrary || room == OtherworldLibraryReserve;
}

static inline bool roomUsesEastLandingDoor(SchoolRoom from, SchoolRoom to)
{
    return (from == OtherworldEastHall && to == OtherworldEastLanding) ||
           (from == OtherworldEastLanding && to == OtherworldEastHall);
}

// Indices into the original SFX_PAIRS table.
typedef enum {
    RoomSoundNone = 0, RoomSoundDoor = 1, RoomSoundHall = 2, RoomSoundTower = 3,
    RoomSoundLanding = 8, RoomSoundAlley = 11, RoomSoundSideHall = 12,
    RoomSoundOtherworld = 13, RoomSoundRoof = 14, RoomSoundBoiler = 17, RoomSoundCount = 25
} RoomSoundPair;

typedef struct {
    SchoolRoom room, other;
    int x, z, nx, nz, halfWidth;
    uint8_t fallbackSound;
} Door;
extern const unsigned roomDoorCount;
const Door *roomDoor(unsigned index);
const Door *roomDoorArrival(unsigned index);
RoomSoundPair roomDoorSound(unsigned index);
unsigned roomEastDoorLock(SchoolRoom from, const Door *arrival);
bool roomLoadTransitions(FILE *file);
typedef enum { CameraArrivalWarp, CameraArrivalRail } RoomCameraArrival;
typedef struct {
    int x, z, heading;
    RoomCameraArrival camera;
} RoomArrival;
RoomArrival roomDoorSpawn(SchoolRoom from, const Door *arrival, int x, int z);

SchoolRoom roomCurrent(void);
bool roomHasNormals(void);
void roomTick(void);
bool roomHasHand(void);
typedef struct { int x, z; } RoomOrigin; // Q12 world coordinates.
RoomOrigin roomOrigin(void);
typedef struct {
    FILE *file;
    const uint8_t *next, *end; // A prefetched sector uses the same decoder.
} RoomInput;

static inline size_t roomRead(void *out, size_t size, size_t count, RoomInput *input)
{
    if (!input->next) return fread(out, size, count, input->file);
    if (count > (size_t)(input->end-input->next)/size) return 0;
    size_t bytes = size*count;
    memcpy(out, input->next, bytes);
    input->next += bytes;
    return count;
}

bool roomLoad(FILE *file, SchoolRoom room, const Door *arrival);
bool roomLoadShared(FILE *file);
int roomStreetUpdate(FILE *file, int x, int z);
void roomStreetRelease(void);
void roomDraw(const Medallion *medal);

#endif
