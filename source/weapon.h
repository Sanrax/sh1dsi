#ifndef SH1_WEAPON_H
#define SH1_WEAPON_H

#include "combat.h"
#include "game_state.h"

typedef struct {
    const int8_t *first, *next;
    int fraction, weight;
} WeaponPose;

void weaponCollect(ItemId weapon);
ItemId weaponEquipped(void);
bool weaponToggleEquip(ItemId weapon);
bool weaponPrepare(const char *dir);
void weaponSave(GameState *point);
void weaponRestore(const GameState *point);
bool weaponActive(void);
bool weaponVisible(void);
void weaponInterrupt(void);
bool weaponReadyInput(bool available, bool toggle, bool held, bool pressed);
const CombatFirearm *weaponTick(bool aim, bool trigger);
WeaponPose weaponPose(void);
void weaponDraw(unsigned firstPalette, unsigned fog);

// Shared by attack controllers. Animation frames are absolute Q12 positions.
typedef struct {
    const char *asset;
    uint16_t lastFrame;
    uint8_t palette;
    bool visibleAtRest;
} WeaponModel;

void weaponPlayEffect(unsigned id);
WeaponPose weaponSample(int frame, int weight);

#endif
