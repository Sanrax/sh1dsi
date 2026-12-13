#include "room_catalog.h"
#include "arena.h"

static const RoomDescription roomDescriptions[] = {
    [MusicRoom] = {"room", MapSchoolUpper, .format = "SHR5", .audio = FxKeys},
    [SchoolCorridor] = {"corridor", MapSchoolUpper},
    [EastCorridor] = {"east", MapSchoolUpper},
    [FirstFloor] = {"firstfloor", MapSchoolGround, MapSchoolRestored, .format = "SHF4", .features = RoomFeatureBell,
        .sceneFrom = BasementStair, .entryScene = RoomSceneChurchBell},
    [SouthHall] = {"south", MapSchoolGround, MapSchoolRestored, .features = RoomFeatureBell},
    [SchoolLobby] = {"schoollobby", MapSchoolGround, MapSchoolRestored, .afterSplitHead = true, .features = RoomFeatureBell},
    [SchoolStreet] = {"schoolstreet", MapOldTown, .afterSplitHead = true, .features = RoomFeatureBell, .storage = RoomStreamed},
    [GordonYard] = {"gordonyard", MapOldTown, .storage = RoomIndexed},
    [GordonHouse] = {"gordonhouse", MapOldTown, .storage = RoomIndexed, .environment = {13,13}},
    [BalkanChurch] = {"balkanchurch", MapChurch, .features = RoomFeatureChurch, .storage = RoomIndexed, .environment = {1,1}},
    [BridgeControl] = {"bridgecontrol", MapOldTown, .features = RoomFeatureDrawbridge, .storage = RoomIndexed},
    [NorthHall] = {"north", MapSchoolGround, .format = "SHU1"},
    [UpperNorthHall] = {"uppernorth", MapSchoolUpper, .format = "SHH1"},
    [ChemistryLab] = {"laboratory", MapSchoolUpper, .format = "SHL3"},
    [EquipmentRoom] = {"equipment", MapSchoolUpper, .format = "SHQ2"},
    [Infirmary] = {"infirmary", MapSchoolGround, MapSchoolRestored, .format = "SHI3"},
    [Courtyard] = {"courtyard", MapSchoolGround, .enemyAssets = {"courtyardenemies"}, .audio = FxMedals},
    [ClockTower] = {"clockroom", MapSchoolGround},
    [FarClockTower] = {"fartower", MapSchoolGround},
    [OtherworldCourtyard] = {"otherworld", MapOtherworldGround, .format = "SHM4",
        .sceneFrom = FarClockTower, .entryScene = RoomSceneOtherworldIntro},
    [OtherworldNorthHall] = {"otherworldnorth", MapOtherworldGround, .features = RoomFeatureWestLatch},
    [OtherworldLobby] = {"otherworldlobby", MapOtherworldGround},
    [OtherworldSideHall] = {"otherworldside", MapOtherworldGround},
    [OtherworldEastLanding] = {"otherworldeast", MapOtherworldGround, .sharedLayout = OtherworldEastHall},
    [OtherworldUpperEastHall] = {"otherworlduppereast", MapOtherworldUpper},
    [OtherworldUpperNorthHall] = {"otherworlduppernorth", MapOtherworldUpper},
    [OtherworldUpperSouthHall] = {"otherworlduppersouth", MapOtherworldUpper},
    [OtherworldLockerRoom] = {"otherworldlocker", MapOtherworldUpper, .format = "SHM5", .features = RoomFeatureLocker},
    [OtherworldLibraryReserve] = {"libraryreserve", MapOtherworldUpper},
    [OtherworldLibrary] = {"library", MapOtherworldUpper},
    [OtherworldEastClassroomNorth] = {"eastclassroomnorth", MapOtherworldUpper},
    [OtherworldEastClassroomSouth] = {"eastclassroomsouth", MapOtherworldUpper},
    [OtherworldSouthHall] = {"otherworldsouth", MapOtherworldGround},
    [OtherworldReception] = {"reception", MapOtherworldGround, .audio = FxSlot},
    [OtherworldWestHall] = {"otherworldwest", MapOtherworldGround, .features = RoomFeatureWestLatch},
    [OtherworldUpperRestroom] = {"restroom", MapOtherworldUpper, .sharedLayout = OtherworldRestroom},
    [OtherworldUpperWestHall] = {"otherworldupperwest", MapOtherworldUpper},
    [TeachersSouth] = {"teacherssouth", MapOtherworldGround},
    [TeachersNorth] = {"teachersnorth", MapOtherworldGround, .features = RoomFeaturePhone},
    [OtherworldStorage] = {"storageroom", MapOtherworldGround},
    [RoofStairs] = {"roofstairs", MapOtherworldUpper},
    [SchoolRooftop] = {"rooftop", MapOtherworldUpper, .format = "SHM3", .audio = FxRoof},
    [NorthClassroom] = {"classroomnorth", MapOtherworldGround},
    [SouthClassroom] = {"classroomsouth", MapOtherworldGround},
    [OtherworldWestClassroomNorth] = {"westclassroomnorth", MapOtherworldUpper},
    [OtherworldWestClassroomSouth] = {"westclassroomsouth", MapOtherworldUpper},
    [TowerPassage] = {"passage", MapSchoolGround},
    [BasementStair] = {"basement", MapSchoolGround, MapSchoolRestored, .features = RoomFeatureBell | RoomFeatureFlashlightOff, .audio = FxBoiler},
    [OtherworldBasementStair] = {"otherworldbasement", MapOtherworldGround},
    [OtherworldBasementStorage] = {"basementstorage", MapOtherworldGround, .format = "SHM6"},
    [OtherworldBoilerRoom] = {"otherworldboiler", MapOtherworldGround, .format = "SHM8", .features = RoomFeatureBoilerLift},
    [SplitHeadArena] = {"splitheadarena", MapSchoolBoss, .features = RoomFeatureArena,
        // MAP1_S05 sets (19.7, -3, -19.1) relative to the (20, -20) room centre.
        .lightOrigin = {-77, -768, 230}},
    [OtherworldMensRestroom] = {"mensrestroom", MapOtherworldGround, .format = "SHM7"},
    [OtherworldEastHall] = {"otherworldeast", MapOtherworldGround},
    [OtherworldRestroom] = {"restroom", MapOtherworldGround},
    [BoilerRoom] = {"boiler", MapSchoolGround, MapSchoolRestored, "restoredboiler", .restoredEnvironment = {7,4}, .features = RoomFeatureBell, .audio = FxBoiler},
};

const unsigned roomIdLimit = sizeof roomDescriptions/sizeof roomDescriptions[0];

const RoomDescription *roomDescription(RoomId room)
{
    return (unsigned)room < roomIdLimit && roomDescriptions[room].asset ?
           &roomDescriptions[room] : NULL;
}

const char *roomAssetName(RoomId room)
{
    const RoomDescription *info = roomDescription(room);
    if (!info) return NULL;
    return info->restoredAsset && arenaCleared() ? info->restoredAsset : info->asset;
}

const char *roomEnemyAsset(RoomId room, unsigned slot)
{
    const RoomDescription *info = roomDescription(room);
    return info && slot < EnemyTextureSlots ? info->enemyAssets[slot] : NULL;
}

MapOverlay roomOverlay(RoomId room)
{
    const RoomDescription *info = roomDescription(room);
    if (!info) return MapNoOverlay;
    return info->restoredOverlay && arenaCleared() ? info->restoredOverlay : info->overlay;
}

unsigned roomFeatures(RoomId room)
{
    const RoomDescription *info = roomDescription(room);
    return info ? info->features : 0;
}

RoomEntryScene roomEntryScene(RoomId from, RoomId room)
{
    const RoomDescription *info = roomDescription(room);
    return info && info->sceneFrom == from ? info->entryScene : RoomSceneNone;
}

RoomStorage roomStorage(RoomId room)
{
    const RoomDescription *info = roomDescription(room);
    return info ? info->storage : RoomFlat;
}

bool roomKeepsOverlay(RoomId from, RoomId next)
{
    return roomStorage(from) != RoomFlat && roomStorage(next) != RoomFlat &&
           roomOverlay(from) == roomOverlay(next);
}

FieldBank roomAudioBank(RoomId room)
{
    const RoomDescription *info = roomDescription(room);
    if (!info || (info->restoredOverlay && arenaCleared())) return FxNone;
    return info->audio;
}
