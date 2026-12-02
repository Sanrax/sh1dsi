#ifndef SH1_SHOTGUN_H
#define SH1_SHOTGUN_H

#include "combat.h"
#include <stdbool.h>
#include <stdint.h>
#include "game_state.h"

typedef struct {
    const int8_t *first, *next;
    int fraction, weight;
} ShotgunPose;

bool shotgunLoad(const char *dir);
void shotgunCollect(void);
bool shotgunEquipped(void);
bool shotgunToggleEquip(void);
unsigned shotgunLoaded(void);
bool shotgunReload(void);
void shotgunSave(GameState *point);
void shotgunRestore(const GameState *point);
bool shotgunActive(void);
void shotgunInterrupt(void);
bool shotgunTick(bool aim, bool trigger);
ShotgunPose shotgunPose(void);
void shotgunDraw(unsigned firstPalette, unsigned fog);

extern const CombatFirearm shotgunFirearm;

#endif
