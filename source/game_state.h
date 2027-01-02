#ifndef SH1_GAME_STATE_H
#define SH1_GAME_STATE_H
#include <stdbool.h>
#include <stdint.h>
#include "inventory.h"
#include "map_overlay.h"

enum { PianoSolved = 1, LatchOpen = 4, NotebookRead = 8, HandOpened = 128 };
enum { SunPlaced = 512, MoonPlaced = 1024, TowerFlags = SunPlaced | MoonPlaced };
enum { BoilerPowered = 2048 };
// USA 1.1 MAP_EVENTS completion IDs. Common boxes are distinct even
// when their rewards share an inventory slot or inspection model.
enum {
    ChemicalTaken = 68, GoldHeld = 69, SilverHeld = 70, PictureCardHeld = 93,
    ShotgunTaken = 95, LibraryReserveKeyTaken = 108, RubberBallHeld = 110,
    ClassroomKeyTaken = 114, GordonKeyTaken = 137, FlaurosTaken = 177, DrawbridgeKeyTaken = 178,
    DrinkHeld = 608, KitHeld = 609, BasementAmpouleTaken = 615, BasementShellsTaken = 616,
    BasementSpareShellsTaken = 617, LobbyKitHeld = 618, LobbyBulletsHeld = 619
};
enum { RoofKeySeen = 1, RoofBallPlugged = 2, RoofValveSign = 4, RoofKeyFlushed = 8 };
enum { RoofPuzzleFlags = RoofKeySeen | RoofBallPlugged | RoofValveSign | RoofKeyFlushed };
enum { ClassroomDoorUnlocked = 32, ClassroomExitUnlatched = 64,
       UpperEastNorthUnlatched = 128, UpperEastSouthUnlatched = 256,
       LowerEastUnlatched = 512 };
enum { EastHallLatches = UpperEastNorthUnlatched | UpperEastSouthUnlatched };
enum { RestoredEastLatch = 1u<<16, RestoredLobbyLatch = 1u<<17,
       SchoolExitWestLatch = 1u<<18, SchoolExitEastLatch = 1u<<19, GordonAddressMarked = 1u<<20,
       GordonDoorUnlocked = 1u<<21, ChurchFilmSeen = 1u<<22, DahliaSeen = 1u<<23,
       DrawbridgePowered = 1u<<26, DrawbridgeLowered = 1u<<27 };
enum { RestoredDoorFlags = RestoredEastLatch | RestoredLobbyLatch | SchoolExitWestLatch | SchoolExitEastLatch,
       ChurchFlags = ChurchFilmSeen | DahliaSeen,
       DrawbridgeFlags = DrawbridgePowered | DrawbridgeLowered,
       RestoredSchoolFlags = RestoredDoorFlags | GordonAddressMarked | GordonDoorUnlocked | ChurchFlags | DrawbridgeFlags,
       SchoolDoorFlags = ClassroomDoorUnlocked | ClassroomExitUnlatched | EastHallLatches |
                         LowerEastUnlatched | RestoredDoorFlags | GordonDoorUnlocked };
enum { BasementGateOpen = 1024 };
enum { ShotgunStallOpen = 32768 };
enum { HandgunCapacity = 15, RifleCapacity = 6, ShotgunCapacity = 6 };
enum { CatLockerOpened = 1, LockerBodyFell = 2, LibraryReserveUnlocked = 8 };
enum { LockerFlags = CatLockerOpened | LockerBodyFell | LibraryReserveUnlocked };
// IDs from the USA 1.1 savegame.
enum { KatanaRoomUnlocked = 57, ChannelingStoneUnlocked = 58, ChainsawFueled = 61,
       GasolineUnlocked = 62, RockDrillFueled = 183 };
enum { PhoneCallCompleted = 98, ReceptionArrows = 1151, WestHallUnlatched = 1181,
       CardSlotInspected = 1206, PictureCardDoorOpened = 1207 };
// MAP1_S05 and MAP1_S06. MAP2_S00 also reads the death and victory bits.
enum { ArenaFireActive = 129, ArenaIntroSeen = 130, SplitHeadDefeated = 131,
       ArenaVictorySeen = 132, AlessaFilmSeen = 133, BoilerReturnSeen = 134,
       SchoolBellStarted = 143 };
enum { LionTaken = 150, WoodmanTaken = 151, ScarecrowTaken = 152, LevinDoorOpen = 153,
       LionOpen = 154, WoodmanOpen = 155, ScarecrowOpen = 156, EclipseDoorOpen = 157,
       EclipseEntered = 158, EclipseSeen = 159, DoghouseArrowsOnly = 912,
       FinneyKeyArrow = 916, FinneyKeyFound = 917, DogYardKeyLine = 918, DogYardKeyFound = 919,
       EllroyKeyCircle = 920, EllroyKeyFound = 921, DoghouseDot = 934 };
enum { GordonDoorOpen = 162, BridgeMotorOn = 164, BridgeSwitchUsed = 165, BridgeSpanDown = 166,
       FlaurosPlaced = 176, ChurchDialogueDone = 179, ChurchMovieDone = 181 };
enum { DifficultyEasy = -1, DifficultyNormal = 0, DifficultyHard = 1 };
enum { MaxPlayerHealth = 100*4096, AmpouleDuration = 300*4096, GameEventWords = 52 };
enum { SplitHeadCleared = 1, ChurchMarked = 4 };
enum { RadioOn = 1, FlashlightOff = 2 };
enum { EnemyMapCount = MapOverlayCount };
enum { EndingGoodPlus = 1, EndingGood = 2, EndingBadPlus = 4, EndingBad = 8, EndingUfo = 16 };
enum { KillLimit = 4000, ClearLimit = 99 };
typedef enum { FightingKill, ShootingKill } KillType;
typedef struct { uint16_t fighting, shooting; } KillCounts;
typedef struct { uint8_t clears, endings, latest, beam; } Completion;

typedef struct {
    int32_t x, z;
    uint32_t ticks, saves;
    int32_t playerHealth;
    uint32_t schoolFlags;
    uint32_t eventFlags[GameEventWords];
    uint16_t yaw, flags;
    uint8_t room, lockerFlags;
    int8_t difficulty;
    uint8_t campaignFlags;
    uint8_t handgunLoaded, rifleLoaded, shotgunLoaded, equippedWeapon;
    uint32_t itemToggles;
    Inventory inventory;
    int32_t healthSaturation;
    // Indexed by original overlay ID and authored spawn slot.
    uint32_t enemyAlive[EnemyMapCount];
    uint32_t paperMapFlags;
    KillCounts kills;
    Completion completion;
} GameState;

static inline void gameStateInit(GameState *state)
{
    *state = (GameState){.playerHealth = MaxPlayerHealth, .difficulty = DifficultyNormal};
    for (unsigned i = 0; i < EnemyMapCount; i++) state->enemyAlive[i] = UINT32_MAX;
}

static inline bool gameBlasterUnlocked(const GameState *state)
{
    return state->completion.clears && (state->completion.endings & EndingUfo);
}

// A Next Fear entry starts a new run. Later saves in that run have a room.
static inline bool gameIsClearSave(const GameState *state)
{
    return !state->room && state->completion.clears;
}

static inline bool gameEvent(const GameState *state, unsigned id)
{
    return id < GameEventWords*32 && (state->eventFlags[id/32] & (1u << (id%32))) != 0;
}

static inline bool gameSetEvent(GameState *state, unsigned id, bool enabled)
{
    if (id >= GameEventWords*32) return false;
    uint32_t mask = 1u << (id%32);
    if (enabled) state->eventFlags[id/32] |= mask;
    else state->eventFlags[id/32] &= ~mask;
    return true;
}

// Keep the version 10 notebook fields and the original overlay flags in
// sync. These events persist even after leaving their source overlay.
static inline void gameSetSchoolFlags(GameState *state, unsigned flags)
{
    state->schoolFlags |= flags;
    // MAP2_S00 MapEvent_KGordonKeyUse, func_800EA960 and func_800EAD2C.
    if (flags & GordonDoorUnlocked) gameSetEvent(state, GordonDoorOpen, true);
    if (flags & DrawbridgePowered) gameSetEvent(state, BridgeMotorOn, true);
    if (flags & DrawbridgeLowered) {
        gameSetEvent(state, BridgeSwitchUsed, true);
        gameSetEvent(state, BridgeSpanDown, true);
    }
    // MAP2_S01 events 1 and 2. Both exits from func_800CED88 set
    // 179 and 176 together. MAP2_S00 func_800EE518 also reads 181.
    if (flags & ChurchFilmSeen) gameSetEvent(state, ChurchMovieDone, true);
    if (flags & DahliaSeen) {
        gameSetEvent(state, ChurchDialogueDone, true);
        gameSetEvent(state, FlaurosPlaced, true);
    }
}

// The title menu initializes or loads this record before each session.
// Notebook candidates and map previews can still use independent copies.
extern GameState activeGame;
void gameStateCapture(void);
void gameStateRestore(void);
int gameDifficulty(void);
void gameRecordKill(KillType type);
bool gameEnemyAlive(unsigned map, unsigned slot);
void gameEnemyDefeat(unsigned map, unsigned slot);
enum { TownEast, TownWest, TownSouth, TownGroupCount };
unsigned gameTownGroup(const GameState *state);
void gameTownEnter(GameState *state);
bool gameTownSelect(GameState *state, unsigned group);

#endif
