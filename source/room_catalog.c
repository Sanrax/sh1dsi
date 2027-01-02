#include "room_catalog.h"
#include "arena.h"
#include "map_layout.h"
#include "game_state.h"

static const RoomVariant restoredSchool = {.overlay = MapSchoolRestored};
static const RoomVariant restoredBoiler = {
    .overlay = MapSchoolRestored, .asset = "restoredboiler", .environment = {7,4}
};

static const RoomDescription roomDescriptions[] = {
#define SCHOOL_CELL(symbol, id, asset, overlay, x, z) [symbol] = {#asset, overlay},
#include "school_cells.def"
#undef SCHOOL_CELL
    [AlleyEntrance] = {"alleyentry", Map0S00, .storage = RoomIndexed,
        .audio = FxOpening, .snow = {0,0,0,0,5,6}, .paperPage = PaperUnavailable},
    [OpeningStreet] = {"openingstreet", Map0S00, .storage = RoomStreamed,
        .audio = FxOpening, .entryScene = RoomSceneOpening, .snow = {0,0,0,0,5,6}, .paperPage = PaperUnavailable},
    [AlleyDeadEnd] = {"alleyend", Map0S00, .storage = RoomIndexed, .audio = FxOpening,
        .environment = {PresetAlleyDark,PresetLighter}, .paperPage = PaperUnavailable},
    [Cafe] = {"cafe", Map0S01, .audio = FxCafe, .storage = RoomIndexed, .sceneFrom = AlleyAmbush,
        .entryScene = RoomSceneCafeWake, .enemyAssets = {"bird"},
        .pickups = "cafeitems", .messages = "cafenotices"},
    [AlleyAmbush] = {"ambush", Map0S00, .storage = RoomIndexed, .audio = FxOpening,
        .enemyAssets = {"alleyenemies"},
        .environment = {PresetAlleyDark,PresetLighter}, .paperPage = PaperUnavailable},
    [NightmareAlley] = {"nightmare", Map0S00, .storage = RoomIndexed, .audio = FxOpening,
        .snow = {0,0,0,0,5,6},
        .environment = {PresetAlleyDark,PresetLighter}, .paperPage = PaperUnavailable},
    [MusicRoom] = {"room", MapSchoolUpper, .audio = FxKeys, .features = RoomFeaturePiano},
    [SchoolCorridor] = {"corridor", MapSchoolUpper},
    [EastCorridor] = {"east", MapSchoolUpper},
    [FirstFloor] = {"firstfloor", MapSchoolGround, &restoredSchool, .features = RoomFeatureBell,
        .sceneFrom = BasementStair, .entryScene = RoomSceneChurchBell,
        .snow = {1055,0,0,0,6,10}},
    [SouthHall] = {"south", MapSchoolGround, &restoredSchool, .features = RoomFeatureBell,
        .snow = {0,0,0,240,6,10}},
    [SchoolLobby] = {"schoollobby", MapSchoolGround, &restoredSchool, .features = RoomFeatureBell,
        .messages = "schoolentry", .snow = {0,0,150,0,6,10}},
    [SchoolStreet] = {"schoolstreet", MapOldTown, .features = RoomFeatureBell | RoomFeatureEclipse,
        .nightAsset = "nightstreet", .storage = RoomStreamed, .enemyAssets = {"townbird","groaner"},
        .sceneFrom = Cafe, .entryScene = RoomSceneCafeExit, .messages = "townnotices", .pickups = "streetkeys",
        .snow = {0,-2855,-1825,-1775,5,6}},
    [TownAlley] = {"alleyentry", MapOldTown, .storage = RoomIndexed, .features = RoomFeatureEclipse, .sharedLayout = AlleyEntrance,
        .snow = {0,0,0,0,5,6}},
    [SketchbookAlley] = {"sketchalley", MapOldTown, .storage = RoomIndexed, .features = RoomFeatureEclipse, .pickups = "alleyitems",
        .snow = {0,0,0,0,5,6}},
    [LevinHouse] = {"levinhouse", MapOldTown, .audio = FxLocks, .storage = RoomIndexed, .environment = {13,13},
        .features = RoomFeatureEclipse, .messages = "levinnotices", .pickups = "levinitems"},
    [LevinYard] = {"levinyard", MapOldTown, .storage = RoomIndexed, .pickups = "yarddrinks",
        .features = RoomFeatureEclipse, .sceneFrom = LevinHouse, .entryScene = RoomSceneEclipse,
        .snow = {0,0,0,0,5,6}},
    [DogYard] = {"dogyard", MapOldTown, .storage = RoomIndexed, .features = RoomFeatureEclipse, .pickups = "yardkey",
        .messages = "yardnotices", .snow = {0,0,0,0,5,6}},
    [GordonYard] = {"gordonyard", MapOldTown, .storage = RoomIndexed, .features = RoomFeatureEclipse,
        .snow = {0,0,0,0,5,6}},
    [GordonHouse] = {"gordonhouse", MapOldTown, .storage = RoomIndexed, .environment = {13,13},
        .snow = {1113,1283,0,3035,5,6}},
    [BalkanChurch] = {"balkanchurch", MapChurch, .features = RoomFeatureChurch, .storage = RoomIndexed, .environment = {1,1}},
    [BridgeControl] = {"bridgecontrol", MapOldTown, .features = RoomFeatureDrawbridge, .storage = RoomIndexed,
        .snow = {-480,-390,3430,3490,5,6}},
    [NorthHall] = {"north", MapSchoolGround},
    [UpperNorthHall] = {"uppernorth", MapSchoolUpper},
    [ChemistryLab] = {"laboratory", MapSchoolUpper},
    [EquipmentRoom] = {"equipment", MapSchoolUpper},
    [Infirmary] = {"infirmary", MapSchoolGround, &restoredSchool,
        .snow = {0,0,1370,0,6,10}},
    [Courtyard] = {"courtyard", MapSchoolGround, .audio = FxMedals, .features = RoomFeatureTower},
    [ClockTower] = {"clockroom", MapSchoolGround, .paperPage = PaperUnavailable},
    [FarClockTower] = {"fartower", MapSchoolGround, .paperPage = PaperUnavailable},
    [OtherworldCourtyard] = {"otherworld", MapOtherworldGround,
        .sceneFrom = FarClockTower, .entryScene = RoomSceneOtherworldIntro},
    [OtherworldNorthHall] = {"otherworldnorth", MapOtherworldGround, .features = RoomFeatureWestLatch},
    [OtherworldLobby] = {"otherworldlobby", MapOtherworldGround},
    [OtherworldSideHall] = {"otherworldside", MapOtherworldGround},
    [OtherworldEastLanding] = {"otherworldeast", MapOtherworldGround, .sharedLayout = OtherworldEastHall},
    [OtherworldUpperEastHall] = {"otherworlduppereast", MapOtherworldUpper},
    [OtherworldUpperNorthHall] = {"otherworlduppernorth", MapOtherworldUpper},
    [OtherworldUpperSouthHall] = {"otherworlduppersouth", MapOtherworldUpper},
    [OtherworldLockerRoom] = {"otherworldlocker", MapOtherworldUpper, .features = RoomFeatureLocker},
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
    [RoofStairs] = {"roofstairs", MapOtherworldUpper, .paperPage = PaperAltRoof},
    [SchoolRooftop] = {"rooftop", MapOtherworldUpper, .audio = FxRoof, .paperPage = PaperAltRoof},
    [NorthClassroom] = {"classroomnorth", MapOtherworldGround},
    [SouthClassroom] = {"classroomsouth", MapOtherworldGround},
    [OtherworldWestClassroomNorth] = {"westclassroomnorth", MapOtherworldUpper},
    [OtherworldWestClassroomSouth] = {"westclassroomsouth", MapOtherworldUpper},
    [TowerPassage] = {"passage", MapSchoolGround, .paperPage = PaperUnavailable},
    [BasementStair] = {"basement", MapSchoolGround, &restoredSchool, .features = RoomFeatureBell | RoomFeatureFlashlightOff, .audio = FxBoiler, .paperPage = PaperBasement},
    [OtherworldBasementStair] = {"otherworldbasement", MapOtherworldGround, .paperPage = PaperAltBasement},
    [OtherworldBasementStorage] = {"basementstorage", MapOtherworldGround, .paperPage = PaperAltBasement},
    [OtherworldBoilerRoom] = {"otherworldboiler", MapOtherworldGround, .features = RoomFeatureBoilerLift, .paperPage = PaperAltBasement},
    [SplitHeadArena] = {"splitheadarena", MapSchoolBoss, .features = RoomFeatureArena,
        // MAP1_S05 sets (19.7, -3, -19.1) relative to the (20, -20) room centre.
        .lightOrigin = {-77, -768, 230}},
    [OtherworldMensRestroom] = {"mensrestroom", MapOtherworldGround},
    [OtherworldEastHall] = {"otherworldeast", MapOtherworldGround},
    [OtherworldRestroom] = {"restroom", MapOtherworldGround},
    [BoilerRoom] = {"boiler", MapSchoolGround, &restoredBoiler, .paperPage = PaperBasement, .features = RoomFeatureBell, .audio = FxBoiler,
        .sceneFrom = SplitHeadArena, .entryScene = RoomSceneBoilerReturn},
};

const unsigned roomIdLimit = sizeof roomDescriptions/sizeof roomDescriptions[0];

const RoomDescription *roomDescription(RoomId room)
{
    return (unsigned)room < roomIdLimit && roomDescriptions[room].asset ?
           &roomDescriptions[room] : NULL;
}

static const RoomVariant *variant(const RoomDescription *info)
{
    return info->restored && arenaCleared() ? info->restored : NULL;
}

static bool night(const RoomDescription *info)
{
    // MAP2_S00 Map_WorldObjectsUpdate restores the original daylight
    // and indoor presets after the school boiler return.
    return (info->features & RoomFeatureEclipse) && gameEvent(&activeGame, EclipseSeen) &&
           !gameEvent(&activeGame, BoilerReturnSeen);
}

EnvironmentPair roomEnvironmentPair(const RoomDescription *info)
{
    if (night(info)) return (EnvironmentPair){PresetAlleyDark, 3};
    const RoomVariant *active = variant(info);
    return active ? active->environment : info->environment;
}

const char *roomAssetName(RoomId room)
{
    const RoomDescription *info = roomDescription(room);
    if (!info) return NULL;
    if (info->nightAsset && night(info)) return info->nightAsset;
    const RoomVariant *active = variant(info);
    return active && active->asset ? active->asset : info->asset;
}

const char *roomEnemyAsset(RoomId room, unsigned slot)
{
    const RoomDescription *info = roomDescription(room);
    if (!info || slot >= EnemyTextureSlots) return NULL;
    // The original spawn table spans the entire floor. Resolve restored
    // variants before selecting an encounter, just as for camera roads.
    static const char *const school[] = {"schoolgrey", "uppergrey", "othergrey", "altuppergrey"};
    MapOverlay map = roomOverlay(room);
    if (!slot && map >= MapSchoolGround && map <= MapOtherworldUpper) return school[map-MapSchoolGround];
    if (slot == 1 && map == MapOtherworldGround) return "creeper";
    if (slot == 1 && map == MapOtherworldUpper) return "uppercreeper";
    return info->enemyAssets[slot];
}

// GameBoot_InGameInit starts with five slots. MAP2_S00 Map_WorldObjectsInit
// sets 2/3/4 by difficulty, then adds and reserves a separate NPC slot.
unsigned mapEnemyLimit(MapOverlay map, int difficulty)
{
    return map == MapOldTown ? 3+difficulty : 5;
}

MapOverlay roomOverlay(RoomId room)
{
    const RoomDescription *info = roomDescription(room);
    if (!info) return MapNoOverlay;
    const RoomVariant *active = variant(info);
    return active ? active->overlay : info->overlay;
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
    if (!info) return FxNone;
    const RoomVariant *active = variant(info);
    return active ? active->audio : info->audio;
}
