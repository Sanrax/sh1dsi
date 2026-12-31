#ifndef SH1_ROOM_H
#define SH1_ROOM_H
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "inventory.h"
#include "medallion.h"
#include "map_overlay.h"

typedef enum {
#define SCHOOL_CELL(symbol, id, asset, overlay, x, z) symbol = id,
#include "school_cells.def"
#undef SCHOOL_CELL
               OpeningStreet = 78, AlleyEntrance = 79, AlleyDeadEnd = 80, NightmareAlley = 81, AlleyAmbush = 82, Cafe = 83,
               TownAlley = 84, SketchbookAlley = 85, LevinHouse = 86, DogYard = 87, LevinYard = 88,
               BridgeControl = 57, BalkanChurch = 56, GordonHouse = 55, GordonYard = 54, SchoolStreet = 53, SchoolLobby = 52, SplitHeadArena = 51, OtherworldMensRestroom = 50, OtherworldBoilerRoom = 49, OtherworldBasementStorage = 48,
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
               TeachersSouth = 6, TeachersNorth = 7, OtherworldUpperNorthHall = 4, OtherworldUpperSouthHall = 5, BasementStair = 3, BoilerRoom = 2 } RoomId;

// Use the same Q12 world bounds as the sector index before subtracting coordinates.
static inline bool roomPointValid(int x, int z)
{
    const int limit = 1024*4096;
    return x >= -limit && x <= limit && z >= -limit && z <= limit;
}

const char *roomAssetName(RoomId room);
const char *roomEnemyAsset(RoomId room, unsigned slot);
MapOverlay roomOverlay(RoomId room);
unsigned mapEnemyLimit(MapOverlay map, int difficulty);
int mapRunSpeed(MapOverlay map, int x, int z);

enum {
    RoomFeatureWestLatch = 1, RoomFeaturePhone = 2, RoomFeatureLocker = 4,
    RoomFeatureBoilerLift = 8, RoomFeatureArena = 16, RoomFeatureBell = 32,
    RoomFeatureFlashlightOff = 64, RoomFeatureChurch = 128, RoomFeatureDrawbridge = 256,
    RoomFeaturePiano = 512, RoomFeatureTower = 1024, RoomFeatureEclipse = 2048
};
typedef enum { RoomSceneNone, RoomSceneOpening, RoomSceneCafeWake, RoomSceneOtherworldIntro, RoomSceneChurchBell, RoomSceneBoilerReturn, RoomSceneCafeExit, RoomSceneEclipse } RoomEntryScene;
unsigned roomFeatures(RoomId room);
RoomEntryScene roomEntryScene(RoomId from, RoomId room);

// Indexed interiors share the sector decoder but only outdoor streams prefetch.
typedef enum { RoomFlat, RoomIndexed, RoomStreamed } RoomStorage;
RoomStorage roomStorage(RoomId room);
bool roomKeepsOverlay(RoomId from, RoomId next);

// Indices into the original SFX_PAIRS table.
typedef enum {
    RoomSoundNone = 0, RoomSoundDoor = 1, RoomSoundHall = 2, RoomSoundTower = 3, RoomSoundGate = 4,
    RoomSoundLanding = 8, RoomSoundAlley = 11, RoomSoundSideHall = 12,
    RoomSoundOtherworld = 13, RoomSoundRoof = 14, RoomSoundBoiler = 17, RoomSoundCount = 25
} RoomSoundPair;

typedef enum { DoorLockFlag, DoorLockWestHall, DoorLockReserve, DoorLockCardSlot, DoorLockEvent } DoorLockKind;
enum {
    DoorUnlatchFromHere = 1, DoorOriginalLatch = 2, DoorSilentWhenLocked = 4,
    DoorHiddenWhenLocked = 8, DoorClosesAfterGordon = 16, DoorClosedAfterSplitHead = 32,
    DoorEventLatch = 64, DoorAfterSplitHead = 128
};
typedef struct {
    uint32_t flag;
    ItemId key;
    uint8_t kind, options;
} DoorLock;

typedef struct {
    RoomId room, other;
    int x, z, nx, nz, halfWidth;
    uint8_t fallbackSound;
    uint8_t oblique; // Authored heading for a non-cardinal TouchObbFacing edge.
    DoorLock lock;
} Door;
extern unsigned roomDoorCount;
const Door *roomDoor(unsigned index);
const Door *roomDoorArrival(unsigned index);
unsigned roomDoorMark(const Door *door, const Door *arrival, bool locked);
RoomSoundPair roomDoorSound(unsigned index);
bool roomDoorAvailable(const Door *door);
bool roomDoorUnlocked(const DoorLock *lock);
bool roomLoadTransitions(FILE *file, MapOverlay layout, MapOverlay active);
typedef enum { CameraArrivalWarp, CameraArrivalRail } RoomCameraArrival;
typedef struct {
    int x, z, heading;
    RoomCameraArrival camera;
} RoomArrival;
RoomArrival roomDoorSpawn(RoomId from, const Door *arrival, int x, int z);

RoomId roomCurrent(void);
void roomTick(void);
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

// Takes ownership of file, including on error. Coordinates are world Q12.
bool roomLoad(FILE *file, RoomId room, int x, int z);
bool roomLoadPlayer(FILE *file);
bool roomStreaming(void);
int roomStreamUpdate(int x, int z);
void roomRelease(void);
void roomDraw(const Medallion *medal);

#endif
