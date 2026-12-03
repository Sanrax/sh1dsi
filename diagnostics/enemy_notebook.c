#include <assert.h>
#include "checkpoint.h"
#include "room.h"

int main(int argc, char **argv)
{
    assert(argc == 2);
    GameState state;
    gameStateInit(&state);
    state.room = Infirmary;
    state.x = 251300;
    state.z = 575897;
    state.yaw = 1024;
    state.flags = PianoSolved | SilverHeld | LatchOpen | NotebookRead | PictureCardHeld;
    state.schoolFlags = ShotgunTaken | ShotgunStallOpen | BasementShellsTaken;
    gameSetEvent(&state, PhoneCallCompleted, true);
    gameSetEvent(&state, PictureCardDoorOpened, true);
    gameSetEvent(&state, CardSlotInspected, true);
    gameSetEvent(&state, WestHallUnlatched, true);
    state.playerHealth = 41*4096;
    state.difficulty = DifficultyHard;
    state.saves = 1;
    state.equippedWeapon = ItemHandgun;
    state.handgunLoaded = 9;
    state.shotgunLoaded = 4;
    state.enemyAlive[MapSchoolGround] &= ~(1u<<2);
    state.enemyAlive[EnemyMapCount-1] &= ~(1u<<31);
    state.inventory = (Inventory){.slots = {
        {ItemShotgun, 1}, {ItemShotgunShells, 3}, {ItemHandgun, 1},
        {ItemHandgunBullets, 3}, {ItemPictureCard, 1}
    }};
    assert(checkpointWrite(argv[1], 0, &state));
}
