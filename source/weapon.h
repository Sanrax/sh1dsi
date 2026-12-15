#ifndef SH1_WEAPON_H
#define SH1_WEAPON_H

#include "combat.h"
#include "game_state.h"

typedef struct {
    const int8_t *first, *next;
    int fraction, weight;
} WeaponPose;

typedef struct {
    ItemId ammo;
    unsigned loaded;
    bool canReload;
} WeaponStock;

WeaponStock weaponStock(ItemId item);
bool weaponReload(ItemId item);
void weaponCollect(ItemId weapon);
void weaponCheckUnlocks(void);
const CombatFirearm *weaponBeam(void);
ItemId weaponEquipped(void);
bool weaponToggleEquip(ItemId weapon);
bool weaponPrepare(const char *dir);
void weaponSave(GameState *point);
void weaponRestore(const GameState *point);
bool weaponActive(void);
void weaponSilence(void);
void weaponMotorContact(void);
bool weaponCanFinish(bool aim);
bool weaponVisible(void);
void weaponInterrupt(void);
bool weaponReadyInput(bool available, bool toggle, bool held, bool pressed);

typedef struct {
    const CombatFirearm *shot;
    const MeleeStrike *strike;
} WeaponAttack;

WeaponAttack weaponTick(bool aim, bool trigger, bool moving, int walk);
bool weaponSwinging(void);
bool weaponLocksMovement(void);
bool weaponLocksWalking(void);
int weaponAttackSpeed(int speed, int dt);
WeaponPose weaponPose(void);
void weaponDraw(unsigned firstPalette, unsigned fog);

// Shared by attack controllers. Animation frames are absolute Q12 positions.
typedef struct {
    const char *asset;
    uint16_t lastFrame;
    bool visibleAtRest;
} WeaponModel;

typedef struct { uint16_t start, end; int16_t rate; } WeaponClip;
void weaponPlayEffect(unsigned id);
void weaponStartMotor(void);
bool weaponPowered(void);
WeaponPose weaponSample(int frame, int weight);

#endif
