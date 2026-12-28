#ifndef SH1_GAME_STATE_H
#define SH1_GAME_STATE_H
#include <stdbool.h>
#include <stdint.h>
#include "inventory.h"
#include "map_overlay.h"

enum { PianoSolved = 1, SilverHeld = 2, LatchOpen = 4, NotebookRead = 8 };
enum { DrinkHeld = 16, KitHeld = 32, ChemicalTaken = 64 };
enum { HandOpened = 128, GoldHeld = 256 };
enum { SunPlaced = 512, MoonPlaced = 1024, TowerFlags = SunPlaced | MoonPlaced };
enum { BoilerPowered = 2048 };
enum { LobbyKitHeld = 4096, LobbyBulletsHeld = 8192, PictureCardHeld = 16384, RubberBallHeld = 32768 };
enum { PickupFlags = SilverHeld | DrinkHeld | KitHeld | ChemicalTaken | GoldHeld |
                     LobbyKitHeld | LobbyBulletsHeld | PictureCardHeld | RubberBallHeld };
enum { RoofKeySeen = 1, RoofBallPlugged = 2, RoofValveSign = 4, RoofKeyFlushed = 8 };
enum { ClassroomKeyTaken = 16 };
enum { RoofPuzzleFlags = RoofKeySeen | RoofBallPlugged | RoofValveSign | RoofKeyFlushed };
enum { RoofFlags = RoofPuzzleFlags | ClassroomKeyTaken };
enum { ClassroomDoorUnlocked = 32, ClassroomExitUnlatched = 64,
       UpperEastNorthUnlatched = 128, UpperEastSouthUnlatched = 256,
       LowerEastUnlatched = 512 };
enum { EastHallLatches = UpperEastNorthUnlatched | UpperEastSouthUnlatched };
enum { RestoredEastLatch = 1u<<16, RestoredLobbyLatch = 1u<<17,
       SchoolExitWestLatch = 1u<<18, SchoolExitEastLatch = 1u<<19, GordonAddressMarked = 1u<<20,
       GordonDoorUnlocked = 1u<<21, ChurchFilmSeen = 1u<<22, DahliaSeen = 1u<<23,
       FlaurosTaken = 1u<<24, DrawbridgeKeyTaken = 1u<<25,
       DrawbridgePowered = 1u<<26, DrawbridgeLowered = 1u<<27 };
enum { RestoredDoorFlags = RestoredEastLatch | RestoredLobbyLatch | SchoolExitWestLatch | SchoolExitEastLatch,
       ChurchFlags = ChurchFilmSeen | DahliaSeen | FlaurosTaken | DrawbridgeKeyTaken,
       DrawbridgeFlags = DrawbridgePowered | DrawbridgeLowered,
       RestoredSchoolFlags = RestoredDoorFlags | GordonAddressMarked | GordonDoorUnlocked | ChurchFlags | DrawbridgeFlags,
       SchoolDoorFlags = ClassroomDoorUnlocked | ClassroomExitUnlatched | EastHallLatches |
                         LowerEastUnlatched | RestoredDoorFlags | GordonDoorUnlocked };
enum { BasementGateOpen = 1024 };
enum { BasementAmpouleTaken = 2048, BasementShellsTaken = 4096, BasementSpareShellsTaken = 8192 };
enum { ShotgunTaken = 16384, ShotgunStallOpen = 32768 };
enum { SupplyFlags = BasementAmpouleTaken | BasementShellsTaken | BasementSpareShellsTaken | ShotgunTaken };
enum { HandgunCapacity = 15, RifleCapacity = 6, ShotgunCapacity = 6 };
enum { CatLockerOpened = 1, LockerBodyFell = 2, LibraryReserveKeyTaken = 4, LibraryReserveUnlocked = 8 };
enum { LockerFlags = CatLockerOpened | LockerBodyFell | LibraryReserveKeyTaken | LibraryReserveUnlocked };
// IDs from the USA 1.1 savegame.
enum { KatanaRoomUnlocked = 57, ChannelingStoneUnlocked = 58, ChainsawFueled = 61,
       GasolineUnlocked = 62, RockDrillFueled = 183 };
enum { PhoneCallCompleted = 98, WestHallUnlatched = 1181,
       CardSlotInspected = 1206, PictureCardDoorOpened = 1207 };
enum { DifficultyEasy = -1, DifficultyNormal = 0, DifficultyHard = 1 };
enum { MaxPlayerHealth = 100*4096, AmpouleDuration = 300*4096, GameEventWords = 52 };
enum { SplitHeadCleared = 1, GordonKeyTaken = 2, ChurchMarked = 4 };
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

// The title menu initializes or loads this record before each session.
// Notebook candidates and map previews can still use independent copies.
extern GameState activeGame;
void gameStateCapture(void);
void gameStateRestore(void);
int gameDifficulty(void);
void gameRecordKill(KillType type);
bool gameEnemyAlive(unsigned map, unsigned slot);
void gameEnemyDefeat(unsigned map, unsigned slot);

#endif
